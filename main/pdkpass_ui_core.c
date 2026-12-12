#define _POSIX_C_SOURCE 200809L
#include "pdkpass_ui_core.h"
#include "pdkpass_season_core.h"
#include "ui_pixel_math.h"

#include <stdio.h>
#include <string.h>
#include <time.h>

// sRGB 单通道 0..255 对应的线性光强度查找表（缩放至 0..65535，遵循 IEC 61966-2-1 gamma 曲线）。
// 使用静态只读表避免在无 FPU 的 ESP32-C3 上执行浮点幂运算，同时准确识别高亮浅色赛道主题。
static const uint16_t s_srgb_linear[256] = {
        0,    20,    40,    60,    80,    99,   119,   139,   159,   179,   199,   219,   241,   264,   288,   313,
      340,   367,   396,   427,   458,   491,   526,   562,   599,   637,   677,   718,   761,   805,   851,   898,
      947,   997,  1048,  1101,  1156,  1212,  1270,  1330,  1391,  1453,  1517,  1583,  1651,  1720,  1790,  1863,
     1937,  2013,  2090,  2170,  2250,  2333,  2418,  2504,  2592,  2681,  2773,  2866,  2961,  3058,  3157,  3258,
     3360,  3464,  3570,  3678,  3788,  3900,  4014,  4129,  4247,  4366,  4488,  4611,  4736,  4864,  4993,  5124,
     5257,  5392,  5530,  5669,  5810,  5953,  6099,  6246,  6395,  6547,  6700,  6856,  7014,  7174,  7335,  7500,
     7666,  7834,  8004,  8177,  8352,  8528,  8708,  8889,  9072,  9258,  9445,  9635,  9828, 10022, 10219, 10417,
    10619, 10822, 11028, 11235, 11446, 11658, 11873, 12090, 12309, 12530, 12754, 12980, 13209, 13440, 13673, 13909,
    14146, 14387, 14629, 14874, 15122, 15371, 15623, 15878, 16135, 16394, 16656, 16920, 17187, 17456, 17727, 18001,
    18277, 18556, 18837, 19121, 19407, 19696, 19987, 20281, 20577, 20876, 21177, 21481, 21787, 22096, 22407, 22721,
    23038, 23357, 23678, 24002, 24329, 24658, 24990, 25325, 25662, 26001, 26344, 26688, 27036, 27386, 27739, 28094,
    28452, 28813, 29176, 29542, 29911, 30282, 30656, 31033, 31412, 31794, 32179, 32567, 32957, 33350, 33745, 34143,
    34544, 34948, 35355, 35764, 36176, 36591, 37008, 37429, 37852, 38278, 38706, 39138, 39572, 40009, 40449, 40891,
    41337, 41785, 42236, 42690, 43147, 43606, 44069, 44534, 45002, 45473, 45947, 46423, 46903, 47385, 47871, 48359,
    48850, 49344, 49841, 50341, 50844, 51349, 51858, 52369, 52884, 53401, 53921, 54445, 54971, 55500, 56032, 56567,
    57105, 57646, 58190, 58737, 59287, 59840, 60396, 60955, 61517, 62082, 62650, 63221, 63795, 64372, 64952, 65535,
};

// 按 BT.601 加权亮度（0.299R + 0.587G + 0.114B）快速判断高对比度卡片文字墨色。
uint32_t pdkpass_ui_contrast_color(uint32_t color)
{
    unsigned r = (color >> 16) & 0xffU;
    unsigned g = (color >> 8) & 0xffU;
    unsigned b = color & 0xffU;
    return r * 299U + g * 587U + b * 114U > 150000U ? UI_INK : 0xFFFFFFU;
}

// 按 Rec.709 系数（0.2126R + 0.7152G + 0.0722B）四舍五入计算相对亮度（0..65535）。
uint32_t pdkpass_ui_color_luminance(uint32_t color)
{
    uint32_t r = s_srgb_linear[(color >> 16) & 0xffU];
    uint32_t g = s_srgb_linear[(color >> 8) & 0xffU];
    uint32_t b = s_srgb_linear[color & 0xffU];
    return (r * 2126U + g * 7152U + b * 722U + 5000U) / 10000U;
}

// 使用整数不等式检验 (L_light + 0.05) / (L_dark + 0.05) >= 4.5（其中 0.05 * 65535 ≈ 3277）。
bool pdkpass_ui_has_text_contrast(uint32_t background, uint32_t foreground)
{
    uint32_t a = pdkpass_ui_color_luminance(background);
    uint32_t b = pdkpass_ui_color_luminance(foreground);
    uint32_t lighter = a > b ? a : b;
    uint32_t darker = a > b ? b : a;
    return 2U * (lighter + 3277U) >= 9U * (darker + 3277U);
}

// 优先选用主题纸白与墨黑以保持视觉统一，若两者对比度均不足 4.5:1 则退回纯白或纯黑。
uint32_t pdkpass_ui_readable_text_color(uint32_t background)
{
    if (pdkpass_ui_has_text_contrast(background, UI_PAPER)) return UI_PAPER;
    if (pdkpass_ui_has_text_contrast(background, UI_INK)) return UI_INK;
    return pdkpass_ui_color_luminance(background) < 11750U ? 0xFFFFFFU : 0x000000U;
}

// 按整数百分比混合两种 RGB 颜色（other_weight 超出 100 时钳位至 100）。
uint32_t pdkpass_ui_color_mix(uint32_t color, uint32_t other, unsigned other_weight)
{
    if (other_weight > 100U) other_weight = 100U;
    unsigned keep = 100U - other_weight;
    unsigned r = (((color >> 16) & 0xffU) * keep +
                  ((other >> 16) & 0xffU) * other_weight + 50U) / 100U;
    unsigned g = (((color >> 8) & 0xffU) * keep +
                  ((other >> 8) & 0xffU) * other_weight + 50U) / 100U;
    unsigned b = ((color & 0xffU) * keep +
                  (other & 0xffU) * other_weight + 50U) / 100U;
    return (r << 16) | (g << 8) | b;
}

// 为历史成绩卡片选择车队/车手代表色：先用成绩自带车队色，再用当前赛季积分榜补全旧缓存。
uint32_t pdkpass_ui_result_driver_accent(const pdkpass_podium_driver_t *result,
                                         const pdkpass_driver_t *drivers,
                                         size_t driver_count,
                                         uint32_t fallback)
{
    if (!result) return fallback;
    if (result->has_accent) return result->accent;
    if (!drivers) return fallback;
    for (size_t i = 0; i < driver_count; i++) {
        const pdkpass_driver_t *driver = &drivers[i];
        if (strncmp(driver->code, result->code, sizeof(driver->code)) == 0) {
            return driver->accent;
        }
    }
    for (size_t i = 0; i < driver_count; i++) {
        const pdkpass_driver_t *driver = &drivers[i];
        if (result->team[0] != '\0' && strcmp(driver->team, result->team) == 0) {
            return driver->accent;
        }
    }
    return fallback;
}

// 组装领奖台展示姓名；仅当三字码与姓氏同时匹配积分榜条目时才补全名字，避免替补车手串名。
void pdkpass_ui_podium_display_name(const pdkpass_podium_driver_t *result,
                                    const pdkpass_driver_t *drivers,
                                    size_t driver_count,
                                    char *out, size_t capacity)
{
    if (!out || capacity == 0U) return;
    if (!result) {
        out[0] = '\0';
        return;
    }
    const char *surname = result->name[0] ? result->name : result->code;
    if (drivers) {
        for (size_t i = 0; i < driver_count; i++) {
            const pdkpass_driver_t *known = &drivers[i];
            if (strncmp(result->code, known->code, sizeof(result->code)) == 0 &&
                known->first_name[0] && strcmp(surname, known->name) == 0) {
                snprintf(out, capacity, "%s %s", known->first_name, surname);
                return;
            }
        }
    }
    snprintf(out, capacity, "%s", surname);
}

// 缩短在顶部圆角牌或首页易超宽的赛道名。
const char *pdkpass_ui_circuit_display_name(const char *circuit)
{
    if (!circuit) return "";
    return strcmp(circuit, "SPA-FRANCORCHAMPS") == 0 ? "SPA" : circuit;
}

// 输出固定 <= 5 字符的分节短名，与详情列表 6 字符前缀列宽保持严格对齐。
const char *pdkpass_ui_session_short_label(pdkpass_session_kind_t session)
{
    switch (session) {
    case PDKPASS_SESSION_FP1:
        return "FP1";
    case PDKPASS_SESSION_SPRINT_QUALIFYING:
        return "SPR Q";
    case PDKPASS_SESSION_SPRINT:
        return "SPR";
    case PDKPASS_SESSION_QUALIFYING:
        return "QUALI";
    case PDKPASS_SESSION_RACE:
        return "RACE";
    default:
        return pdkpass_session_label(session);
    }
}

// 离线内置赛历只保存三场代表性时间；通过第二场前缀区分冲刺周末与常规周末。
pdkpass_session_kind_t pdkpass_ui_detail_middle_session(const pdkpass_race_t *race)
{
    return race && strncmp(race->session_two_cn, "SPR Q", 5U) == 0
               ? PDKPASS_SESSION_SPRINT_QUALIFYING
               : PDKPASS_SESSION_QUALIFYING;
}

// 将内置赛历中的北京时间短串（如 "QUALI 07 MAR 13:00"）解析为精确 UTC 秒。
// 未公布的场次（如 "TIME TBD"）返回 0，绝不猜测或外推缺失场次。
int64_t pdkpass_ui_calendar_session_start(unsigned year, const char *line)
{
    if (!line || year < 2026U || year > 2100U) return 0;
    char month[4], extra;
    unsigned day, hour, minute;
    const char *date = strchr(line, ' ');
    while (date) {
        while (*date == ' ') date++;
        if (*date >= '0' && *date <= '9') break;
        date = strchr(date, ' ');
    }
    if (!date || sscanf(date, "%u %3s %u:%u %c", &day, month,
                        &hour, &minute, &extra) != 4 || day < 1U || day > 31U ||
        hour > 23U || minute > 59U) return 0;
    static const char *const months[] = {
        "JAN", "FEB", "MAR", "APR", "MAY", "JUN",
        "JUL", "AUG", "SEP", "OCT", "NOV", "DEC",
    };
    unsigned m = 0;
    while (m < 12U && strcmp(month, months[m]) != 0) m++;
    if (m == 12U) return 0;
    char iso[40];
    snprintf(iso, sizeof(iso), "%04u-%02u-%02uT%02u:%02u:00+08:00",
             year, m + 1U, day, hour, minute);
    int64_t start = 0;
    return pdkpass_parse_iso8601_utc(iso, &start) ? start : 0;
}

// 生成网络设置页的每类数据同步摘要行：
// 1. 若有本赛季（按北京时间年份判定）的检查时间戳，显示 "LABEL YY.MM.DD"；
// 2. 若本赛季已有本地缓存但无本赛季时间戳，优先提示 "CACHE DATE?"；
// 3. 若时间戳属于旧赛季且本赛季尚无缓存，显示 "<LABEL> <YEAR> NO SYNC"；
// 4. 其余情况显示 "<LABEL> NEVER"。
void pdkpass_ui_format_sync_line(pdkpass_sync_status_t service,
                                 unsigned season_year,
                                 int64_t last_utc,
                                 bool cached,
                                 char *line,
                                 size_t size)
{
    static const char *const labels[] = {"CAL SYNC", "RESULTS", "DRIVERS", "TEAMS"};
    static const char *const cache_labels[] = {"CAL", "RESULT", "DRIVERS", "TEAMS"};
    if (!line || size == 0U) return;
    if ((unsigned)service >= PDKPASS_SYNC_STATUS_COUNT) {
        line[0] = '\0';
        return;
    }
    const char *label = labels[service];
    bool other_season = false;
    if (last_utc > 0) {
        time_t local = (time_t)(last_utc + PDKPASS_BEIJING_OFFSET_SECONDS);
        struct tm parts;
        gmtime_r(&local, &parts);
        unsigned date_year = (unsigned)(parts.tm_year + 1900);
        other_season = season_year != 0U && date_year != season_year;
        if (!other_season) {
            snprintf(line, size, "%s %02u.%02d.%02d", label,
                     date_year % 100U, parts.tm_mon + 1, parts.tm_mday);
            return;
        }
    }
    if (cached) {
        snprintf(line, size, "%s CACHE DATE?", cache_labels[service]);
    } else if (other_season) {
        snprintf(line, size, "%s %u NO SYNC", cache_labels[service], season_year);
    } else {
        snprintf(line, size, "%s NEVER", label);
    }
}
