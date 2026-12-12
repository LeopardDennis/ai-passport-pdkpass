#include "pdkpass_ui.h"

#include "bsp_battery.h"
#include "bsp_display.h"
#include "pdkpass_data.h"
#include "pdkpass_font.h"
#include "pdkpass_power.h"
#include "pdkpass_model.h"
#include "pdkpass_results.h"
#include "pdkpass_reminder.h"
#include "pdkpass_sound.h"
#include "esp_timer.h"
#include "pdkpass_schedule.h"
#include "pdkpass_season_core.h"
#include "pdkpass_season.h"
#include "pdkpass_sync_policy.h"
#include "pdkpass_theme.h"
#include "pdkpass_tracks.h"
#include "pdkpass_ui_core.h"
#include "pdkpass_wifi_qr.h"
#include "ui_pixel.h"
#include "ui_pixel_math.h"
#include "lvgl.h"

#include <limits.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#define CONTENT_X 8
#define CONTENT_Y 82
#define CONTENT_W 224
#define CONTENT_H 191
#define STATUS_X 8
#define STATUS_Y 52
#define STATUS_W 224
#define STATUS_H 23
#define FOOTER_X 8
#define FOOTER_Y 281
#define FOOTER_W 224
#define FOOTER_H 32
#define FOOTER_TEXT_PAD 4
#define INNER_W 210
#define INNER_H 177
#define CALENDAR_ROWS 5
#define STANDINGS_ROWS 5
#define IDLE_DIM_SECONDS 30
#define IDLE_OFF_SECONDS 90
#define CLOCK_FALLBACK_PERIOD_MS 86400000U
#define BEIJING_OFFSET_SECONDS 28800LL

static lv_obj_t *s_screen;
static lv_obj_t *s_reminder_layer;
static lv_obj_t *s_status;
static lv_obj_t *s_content;
static lv_obj_t *s_hint_box;
static lv_obj_t *s_hint;
static char s_home_session_text[22];
static lv_obj_t *s_battery;
static lv_obj_t *s_battery_fill;
static lv_obj_t *s_battery_tip;
static int s_battery_soc = -1;
static lv_obj_t *s_network;
static lv_obj_t *s_status_left;
static lv_obj_t *s_status_right;

static lv_timer_t *s_idle_timer;
static lv_timer_t *s_clock_timer;
static lv_timer_t *s_sync_timer;
static pdkpass_state_t s_state;
static pdkpass_season_snapshot_t s_season;
static pdkpass_team_snapshot_t s_team_standings;
static pdkpass_detail_session_t s_detail_sessions[PDKPASS_SESSION_COUNT];
static bool s_detail_default_pending;
static unsigned s_detail_year;
static int32_t s_detail_meeting;
static size_t s_detail_race = SIZE_MAX;

static bool s_time_valid;
static bool s_time_estimated;
static uint32_t s_last_activity;
static bool s_needs_render;
static int s_list_page = -1;
static size_t s_list_start;
static size_t s_list_selected = (size_t)-1;
static lv_obj_t *s_list_rows[STANDINGS_ROWS];
static lv_obj_t *s_list_footer;
static lv_obj_t *s_network_cards[4];
static lv_timer_t *s_reminder_timer;
static bool s_reminder_visible, s_reminder_was_dark;
static uint32_t s_reminder_previous_activity;
static pdkpass_reminder_entry_t s_reminder_alert;
static unsigned s_idle_stage;
static uint32_t s_status_background = UI_SKY;
static uint32_t s_battery_background = UINT32_MAX;
static pdkpass_network_state_t s_network_state = PDKPASS_NETWORK_STARTING;
static char s_setup_ssid[33];
static char s_setup_password[16];
static int64_t s_sync_cooldown_until_us;
static char s_setup_error[32];
static unsigned s_setup_seconds_left;
static bool s_hotspot_active;
static bool s_setup_show_info;
static bool s_setup_qr_failed;
static lv_obj_t *s_setup_countdown;
static lv_point_precise_t s_track_points[49];
static uint32_t s_results_sync_generation, s_results_notice_until;
static uint32_t s_points_sync_generation[PDKPASS_POINTS_TARGET_COUNT];
static uint32_t s_points_notice_until[PDKPASS_POINTS_TARGET_COUNT];
static uint32_t s_sync_reject_until;
static pdkpass_page_t s_sync_reject_page;
static char s_sync_reject_hint[28];
static bool s_schedule_retry;
static void render(void);

static lv_obj_t *make_block(lv_obj_t *parent, int x, int y, int w, int h,
                            uint32_t color)
{
    lv_obj_t *obj = lv_obj_create(parent);
    lv_obj_remove_flag(obj, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_pos(obj, x, y);
    lv_obj_set_size(obj, w, h);
    lv_obj_set_style_radius(obj, 0, 0);
    lv_obj_set_style_border_width(obj, 0, 0);
    lv_obj_set_style_pad_all(obj, 0, 0);
    lv_obj_set_style_bg_color(obj, lv_color_hex(color), 0);
    return obj;
}

static lv_obj_t *make_card(lv_obj_t *parent, int x, int y, int w, int h,
                           uint32_t color, int border)
{
    lv_obj_t *card = make_block(parent, x, y, w, h, color);
    lv_obj_set_style_border_color(card, lv_color_hex(UI_INK), 0);
    lv_obj_set_style_border_width(card, border, 0);
    return card;
}

static lv_obj_t *make_label(lv_obj_t *parent, const char *text, int x, int y,
                            int width, const lv_font_t *font, uint32_t color)
{
    if (font == &lv_font_unscii_8) {
        font = &pdkpass_body_font;
        y -= 2;
    }
    lv_obj_t *label = lv_label_create(parent);
    lv_label_set_text(label, text);
    lv_label_set_long_mode(label, LV_LABEL_LONG_CLIP);
    lv_obj_set_pos(label, x, y);
    lv_obj_set_width(label, width);
    lv_obj_set_style_text_font(label, font, 0);
    lv_obj_set_style_text_color(label, lv_color_hex(color), 0);
    return label;
}

static lv_obj_t *make_center_label(lv_obj_t *parent, const char *text,
                                   int x, int y, int width,
                                   const lv_font_t *font, uint32_t color)
{
    lv_obj_t *label = make_label(parent, text, x + 3, y, width - 6, font, color);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);
    return label;
}

// 首页高频切站复用控件组：仅在首次进入常规首页时构建，UP/DOWN 切换分站或时钟刷新时原地更新属性，
// 避免在 64 KB 固定 LVGL 内存池中反复销毁/重建缩放标签与进度条色块。
typedef struct {
    bool ready;
    lv_obj_t *round;
    lv_obj_t *country;
    lv_obj_t *circuit;
    lv_obj_t *date;
    lv_obj_t *race_card;
    lv_obj_t *race_time;
    lv_obj_t *page;
    lv_obj_t *progress[6];
} home_view_t;

// 赛道详情页复用控件组：同一分站翻阅各分节时保留顶部赛道矢量轮廓与里程/圈数卡片，
// 仅原地刷新底部 3 行分节卡片，显著缩小 SPI 单缓冲刷新脏区。
typedef struct {
    bool ready;
    unsigned year;
    size_t race_index;
    uint16_t circuit_length_m;
    uint8_t laps;
    lv_obj_t *rows[PDKPASS_DETAIL_ROWS];
    lv_obj_t *names[PDKPASS_DETAIL_ROWS];
    lv_obj_t *infos[PDKPASS_DETAIL_ROWS];
    lv_obj_t *empty_label;
} detail_view_t;

typedef enum {
    RESULTS_VIEW_NONE = 0,
    RESULTS_VIEW_NOTICE,
    RESULTS_VIEW_PODIUM,
} results_view_mode_t;

// 分节成绩页复用控件组：在同一分站各分节（FP1..RACE）间切换时，若同为提示态或同为领奖台态，
// 直接原地刷新卡片颜色和文本缩放，无需清空重建整个内容面板。
typedef struct {
    results_view_mode_t mode;
    lv_obj_t *notices[3];
    lv_obj_t *cards[PDKPASS_PODIUM_SIZE];
    lv_obj_t *positions[PDKPASS_PODIUM_SIZE];
    lv_obj_t *codes[PDKPASS_PODIUM_SIZE];
    lv_obj_t *names[PDKPASS_PODIUM_SIZE];
    lv_obj_t *teams[PDKPASS_PODIUM_SIZE];
} results_view_t;

static home_view_t s_home_view;
static detail_view_t s_detail_view;
static results_view_t s_results_view;

static void update_fit_body_label(lv_obj_t *label, const char *text,
                                  int width, uint32_t color)
{
    lv_point_t size;
    lv_text_get_size(&size, text, &pdkpass_body_font, 0, 0,
                     LV_COORD_MAX, LV_TEXT_FLAG_NONE);
    int source_width = size.x + 2;
    lv_label_set_text(label, text);
    lv_obj_set_width(label, source_width);
    lv_obj_set_style_text_color(label, lv_color_hex(color), 0);
    lv_obj_set_style_transform_pivot_x(label, 0, 0);
    lv_obj_set_style_transform_scale_x(label,
        source_width > width ? width * 256 / source_width : 256, 0);
}

static lv_obj_t *make_fit_body_label(lv_obj_t *parent, const char *text,
                                     int x, int y, int width, uint32_t color)
{
    lv_obj_t *label = make_label(parent, "", x, y, width,
                                 &pdkpass_body_font, color);
    update_fit_body_label(label, text, width, color);
    return label;
}

static lv_obj_t *make_zoom_label(lv_obj_t *parent, const char *text,
                                 int x, int y, int width, uint32_t color)
{
    int logical_width = width / 2;
    lv_obj_t *label = make_center_label(parent, text,
        x + (width - logical_width) / 2, y + 8, logical_width,
        &lv_font_unscii_16, color);
    lv_obj_set_style_transform_pivot_x(label, logical_width / 2, 0);
    lv_obj_set_style_transform_pivot_y(label, 8, 0);
    lv_obj_set_style_transform_scale(label, 512, 0);
    return label;
}

static void update_medium_label(lv_obj_t *label, const char *text,
                                int x, int y, int width, uint32_t color)
{
    x += 3;
    width -= 6;
    lv_point_t size;
    lv_text_get_size(&size, text, &pdkpass_body_font, 0, 0,
                     LV_COORD_MAX, LV_TEXT_FLAG_NONE);
    const int scale = size.x > 0 && size.x * 282 > width * 256
                          ? width * 256 / size.x : 282;
    int logical_width = width * 256 / scale + 6;
    lv_label_set_text(label, text);
    lv_obj_set_pos(label, x + (width - logical_width) / 2 + 3, y + 6);
    lv_obj_set_width(label, logical_width - 6);
    lv_obj_set_style_text_color(label, lv_color_hex(color), 0);
    lv_obj_set_style_transform_pivot_x(label, logical_width / 2, 0);
    lv_obj_set_style_transform_scale_x(label, scale, 0);
}

static lv_obj_t *make_medium_label(lv_obj_t *parent, const char *text,
                                   int x, int y, int width, uint32_t color)
{
    lv_obj_t *label = make_center_label(parent, "", 0, y + 8, 12,
                                        &lv_font_unscii_8, color);
    update_medium_label(label, text, x, y, width, color);
    return label;
}

static void update_fit_zoom_label(lv_obj_t *label, const char *text,
                                  int x, int y, int width, uint32_t color)
{
    const int margin = 8;
    const int available_width = width - margin;
    lv_point_t text_size;
    lv_text_get_size(&text_size, text, &lv_font_unscii_16, 0, 0,
                     LV_COORD_MAX, LV_TEXT_FLAG_NONE);
    int scale = ui_pixel_fit_scale(text_size.x, available_width, 512);
    lv_label_set_text(label, text);
    lv_obj_set_style_text_color(label, lv_color_hex(color), 0);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);
    if (scale >= 512) {
        int logical_width = width / 2;
        lv_obj_set_pos(label, x + (width - logical_width) / 2 + 3, y + 8);
        lv_obj_set_width(label, logical_width - 6);
        lv_obj_set_style_transform_pivot_x(label, logical_width / 2, 0);
        lv_obj_set_style_transform_pivot_y(label, 8, 0);
        lv_obj_set_style_transform_scale(label, 512, 0);
        return;
    }
    int logical_width = available_width * 256 / scale;
    lv_obj_set_pos(label, x + (width - logical_width) / 2, y + 8);
    lv_obj_set_width(label, logical_width);
    lv_obj_set_style_transform_pivot_x(label, logical_width / 2, 0);
    lv_obj_set_style_transform_pivot_y(label, 8, 0);
    lv_obj_set_style_transform_scale_x(label, scale, 0);
    // Keep long names at title height even below their natural font width;
    // switching to the body font here makes UNITED STATES abruptly smaller.
    lv_obj_set_style_transform_scale_y(label,
        scale < 384 ? 384 : scale, 0);
}

static lv_obj_t *make_fit_zoom_label(lv_obj_t *parent, const char *text,
                                     int x, int y, int width, uint32_t color)
{
    lv_obj_t *label = make_label(parent, "", x, y + 8, width / 2,
                                 &lv_font_unscii_16, color);
    update_fit_zoom_label(label, text, x, y, width, color);
    return label;
}

static uint32_t contrast_color(uint32_t color)
{
    return pdkpass_ui_contrast_color(color);
}

static bool has_text_contrast(uint32_t background, uint32_t foreground)
{
    return pdkpass_ui_has_text_contrast(background, foreground);
}

static uint32_t readable_text_color(uint32_t background)
{
    return pdkpass_ui_readable_text_color(background);
}

static uint32_t color_mix(uint32_t color, uint32_t other, unsigned other_weight)
{
    return pdkpass_ui_color_mix(color, other, other_weight);
}

// Scale from the glyph center so all reminder text stays aligned on the
// 240-pixel display. Long circuit and session names fit without clipping.
static lv_obj_t *reminder_label(lv_obj_t *parent, const char *text,
                                 int center_y, int max_width,
                                 const lv_font_t *font, int scale,
                                 uint32_t color)
{
    lv_point_t size;
    lv_text_get_size(&size, text, font, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
    int width = size.x > 0 ? size.x + 2 : 2;
    int height = size.y > 0 ? size.y : 16;
    int scale_x = width * scale > max_width * 256 ?
                  max_width * 256 / width : scale;
    lv_obj_t *label = make_label(parent, text, (240 - width) / 2,
                                  center_y - height / 2, width, font, color);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_transform_pivot_x(label, width / 2, 0);
    lv_obj_set_style_transform_pivot_y(label, height / 2, 0);
    lv_obj_set_style_transform_scale_x(label, scale_x, 0);
    lv_obj_set_style_transform_scale_y(label, scale, 0);
    return label;
}

static uint32_t result_driver_accent(const pdkpass_podium_driver_t *result,
                                     uint32_t fallback)
{
    return pdkpass_ui_result_driver_accent(result, s_season.drivers,
                                           s_season.driver_count, fallback);
}

static uint32_t result_team_text_color(const char *team, uint32_t background,
                                       uint32_t driver_ink)
{
    (void)team;
    (void)driver_ink;
    return readable_text_color(background);
}

static void podium_display_name(const pdkpass_podium_driver_t *result,
                                char *out, size_t capacity)
{
    pdkpass_ui_podium_display_name(result, s_season.drivers,
                                   s_season.driver_count, out, capacity);
}

static void set_gradient(lv_obj_t *obj, uint32_t top, uint32_t bottom)
{
    lv_obj_set_style_bg_color(obj, lv_color_hex(top), 0);
    lv_obj_set_style_bg_grad_color(obj, lv_color_hex(bottom), 0);
    lv_obj_set_style_bg_grad_dir(obj, LV_GRAD_DIR_VER, 0);
}

static void content_reset(uint32_t top, uint32_t bottom)
{
    s_setup_countdown = NULL;
    s_list_page = -1;
    s_list_selected = (size_t)-1;
    memset(s_list_rows, 0, sizeof(s_list_rows));
    s_list_footer = NULL;
    memset(s_network_cards, 0, sizeof(s_network_cards));
    memset(&s_home_view, 0, sizeof(s_home_view));
    memset(&s_detail_view, 0, sizeof(s_detail_view));
    memset(&s_results_view, 0, sizeof(s_results_view));
    lv_obj_clean(s_content);
    set_gradient(s_content, top, bottom);
}

static pdkpass_theme_t theme_for_race(const pdkpass_race_t *race)
{
    pdkpass_theme_t theme = {
        .top = UI_SKY,
        .bottom = UI_SKY_DARK,
    };
    if (race) pdkpass_theme_get(race->circuit, &theme);
    return theme;
}

static const char *circuit_display_name(const char *circuit)
{
    return pdkpass_ui_circuit_display_name(circuit);
}

static const char *detail_session_short_label(pdkpass_session_kind_t session)
{
    return pdkpass_ui_session_short_label(session);
}

static pdkpass_session_kind_t detail_middle_session(const pdkpass_race_t *race)
{
    return pdkpass_ui_detail_middle_session(race);
}

static void detail_session_line(pdkpass_session_kind_t session,
                                char *output, size_t capacity)
{
    if (!output || capacity == 0U) return;
    const pdkpass_detail_session_t *schedule = &s_detail_sessions[session];
    if (schedule->cancelled) {
        snprintf(output, capacity, "%-5s CANCELLED",
                 detail_session_short_label(session));
    } else if (schedule->start_utc > 0) {
        pdkpass_format_beijing_session(detail_session_short_label(session),
                                       schedule->start_utc, output, capacity);
    } else if (schedule->result_ready) {
        snprintf(output, capacity, "%-5s RESULT READY", detail_session_short_label(session));
    } else {
        snprintf(output, capacity, "%-5s TIME TBD", detail_session_short_label(session));
    }
}

static void set_title(const char *text)
{
    ui_pixel_screen_set_title(s_screen, text);
}

static void set_status(const char *text, uint32_t background)
{
    if (s_status_background == background &&
        strcmp(lv_label_get_text(s_network), text) == 0) return;
    s_status_background = background;
    set_gradient(s_status, background,
                 background == UI_SKY ? UI_SKY_DARK : background);
    lv_label_set_text(s_network, text);
    lv_obj_set_style_text_color(s_network,
        lv_color_hex(readable_text_color(background)), 0);
    pdkpass_ui_battery_update(s_battery_soc);
    lv_obj_add_flag(s_status_left, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(s_status_right, LV_OBJ_FLAG_HIDDEN);
}

static void show_status_flags(void)
{
    // The right-hand status area now carries the battery reading.
    lv_obj_add_flag(s_status_left, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(s_status_right, LV_OBJ_FLAG_HIDDEN);
}

static void set_hint(const char *text)
{
    if (strcmp(lv_label_get_text(s_hint), text) == 0) return;
    lv_label_set_text(s_hint, text);

    // Fit long hints in width only; shorter status messages restore the
    // full available-width centered label and unscaled text height.
    lv_point_t size;
    lv_text_get_size(&size, text, &pdkpass_body_font, 0, 0,
                     LV_COORD_MAX, LV_TEXT_FLAG_NONE);
    const int available_width = FOOTER_W - 6 - 2 * FOOTER_TEXT_PAD;
    const int source_width = size.x + 2;
    const int scale = ui_pixel_fit_scale(source_width, available_width, 256);
    const int label_width = scale < 256 ? source_width : available_width;
    lv_obj_set_width(s_hint, label_width);
    lv_obj_set_style_transform_pivot_x(s_hint, 0, 0);
    lv_obj_set_style_transform_scale_x(s_hint, scale, 0);
    lv_obj_set_x(s_hint,
        FOOTER_TEXT_PAD + (available_width - label_width * scale / 256) / 2);
}

static bool sync_notice_active(uint32_t until)
{
    return until && (int32_t)(until - lv_tick_get()) > 0;
}

static void update_manual_hint(void)
{
    if (s_sync_reject_page == s_state.page && s_sync_cooldown_until_us) {
        int64_t remaining = s_sync_cooldown_until_us - esp_timer_get_time();
        if (remaining > 0) {
            char cooldown[32];
            snprintf(cooldown, sizeof(cooldown), "WAIT %us TO SYNC", (unsigned)((remaining + 999999) / 1000000));
            set_hint(cooldown);
            return;
        }
        s_sync_cooldown_until_us = 0;
        s_sync_reject_until = 0;
    }
    bool results = s_state.page == PDKPASS_PAGE_RESULTS;
    bool points = s_state.page == PDKPASS_PAGE_STANDINGS ||
                  s_state.page == PDKPASS_PAGE_TEAM_STANDINGS;
    if (!results && !points) return;
    if (s_sync_reject_page == s_state.page &&
        sync_notice_active(s_sync_reject_until)) {
        set_hint(s_sync_reject_hint);
        return;
    }
    pdkpass_manual_status_t status;
    char hint[32];
    if (results) {
        size_t race_index;
        if (pdkpass_results_manual_status(&race_index, &status) &&
            race_index == s_state.selected_race &&
            status.session == (unsigned)s_state.selected_session &&
            (status.state == PDKPASS_MANUAL_RUNNING ||
             sync_notice_active(s_results_notice_until))) {
            const char *word = status.state == PDKPASS_MANUAL_RUNNING ? "SYNCING..." :
                status.state == PDKPASS_MANUAL_UPDATED ? "UPDATED" :
                status.state == PDKPASS_MANUAL_UNCHANGED ? "NO NEW DATA" :
                status.state == PDKPASS_MANUAL_PARTIAL ? "PARTIAL UPDATE" :
                status.state == PDKPASS_MANUAL_NOT_READY ? "RESULT PENDING" :
                status.state == PDKPASS_MANUAL_OFFLINE ? "WIFI OFFLINE" :
                status.state == PDKPASS_MANUAL_TIMED_OUT ? "SYNC TIMEOUT" : "SYNC FAILED";
            snprintf(hint, sizeof(hint), "%s %s",
                     detail_session_short_label(status.session), word);
            set_hint(hint);
            return;
        }
        set_hint("UP/DN OK:SYNC HOLD:BACK");
        return;
    }
    pdkpass_points_target_t target = s_state.page == PDKPASS_PAGE_TEAM_STANDINGS
        ? PDKPASS_POINTS_TEAMS : PDKPASS_POINTS_DRIVERS;
    if (pdkpass_season_manual_status(target, &status) &&
        (status.state == PDKPASS_MANUAL_RUNNING ||
         sync_notice_active(s_points_notice_until[target]))) {
        const char *word = status.state == PDKPASS_MANUAL_RUNNING ? "SYNCING..." :
            status.state == PDKPASS_MANUAL_UPDATED ? "UPDATED" :
            status.state == PDKPASS_MANUAL_UNCHANGED ? "NO NEW DATA" :
            status.state == PDKPASS_MANUAL_PARTIAL ? "PARTIAL UPDATE" :
            status.state == PDKPASS_MANUAL_OFFLINE ? "WIFI OFFLINE" :
            status.state == PDKPASS_MANUAL_TIMED_OUT ? "SYNC TIMEOUT" : "SYNC FAILED";
        snprintf(hint, sizeof(hint), "POINTS %s", word);
        set_hint(hint);
        return;
    }
    set_hint("UP/DN OK:SYNC HOLD:HOME");
}

static void manual_sync_tick(lv_timer_t *timer)
{
    if (s_idle_stage == 2) {
        if (timer) lv_timer_pause(timer);
        return;
    }
    pdkpass_manual_status_t status;
    size_t race_index;
    bool redraw_results = false;
    if (pdkpass_results_manual_status(&race_index, &status) &&
        status.generation != s_results_sync_generation) {
        s_results_sync_generation = status.generation;
        s_results_notice_until = status.state == PDKPASS_MANUAL_RUNNING
            ? 0U : lv_tick_get() + 3000U;
        redraw_results = s_state.page == PDKPASS_PAGE_RESULTS &&
                         race_index == s_state.selected_race &&
                         status.session == (unsigned)s_state.selected_session;
    }
    for (unsigned target = 0; target < PDKPASS_POINTS_TARGET_COUNT; ++target) {
        if (pdkpass_season_manual_status((pdkpass_points_target_t)target, &status) &&
            status.generation != s_points_sync_generation[target]) {
            s_points_sync_generation[target] = status.generation;
            s_points_notice_until[target] = status.state == PDKPASS_MANUAL_RUNNING
                ? 0U : lv_tick_get() + 3000U;
        }
    }
    if (redraw_results || s_schedule_retry) render();
    update_manual_hint();
}

static void title_for_season(char *output, size_t capacity,
                             const char *prefix)
{
    snprintf(output, capacity, "%s %02u", prefix,
             (unsigned)(s_season.year % 100U));
}

#include "pdkpass_ui_network.inc"

static void render_season_complete(void)
{
    memset(&s_team_standings, 0, sizeof(s_team_standings));
    pdkpass_season_team_snapshot(&s_team_standings);
    char title[20];
    title_for_season(title, sizeof(title), "PDKPASS");
    set_title(title);
    set_status("FINAL FLAG", UI_RED);
    content_reset(UI_SKY, UI_SKY_DARK);

    make_zoom_label(s_content, "SEASON", 0, 12, INNER_W, 0xFFFFFF);
    make_medium_label(s_content, "COMPLETE", 0, 55, INNER_W, UI_YELLOW);
    make_center_label(s_content, "THE FINAL FLAG IS OUT", 0, 103, INNER_W,
                      &lv_font_unscii_16, 0xFFFFFF);
    lv_obj_t *offline = make_card(s_content, 8, 133, 194, 31,
                                  UI_PAPER, 3);
    make_center_label(offline, "SEASON DATA SAVED", 0, 7, 188,
                      &lv_font_unscii_8, UI_INK);
    set_hint("UP/DN:BROWSE RACES");
}

static const char *network_word(void)
{
    switch (s_network_state) {
    case PDKPASS_NETWORK_SETUP: return "SETUP";
    case PDKPASS_NETWORK_CONNECTING: return "WIFI...";
    case PDKPASS_NETWORK_SYNCING: return "TIME...";
    case PDKPASS_NETWORK_ONLINE: return "WIFI OK";
    case PDKPASS_NETWORK_OFFLINE: return "WIFI OFF";
    case PDKPASS_NETWORK_TIME_ERROR: return "NTP ERR";
    default: return "NET...";
    }
}

static void update_home_status(void)
{
    char text[32];
    if (s_time_valid) {
        time_t local = (time_t)((int64_t)time(NULL) +
                                BEIJING_OFFSET_SECONDS);
        struct tm parts;
        gmtime_r(&local, &parts);
        snprintf(text, sizeof(text), "%s | %02d.%02d", network_word(),
                 parts.tm_mon + 1, parts.tm_mday);
    } else if (s_time_estimated) {
        time_t local = (time_t)((int64_t)time(NULL) +
                                BEIJING_OFFSET_SECONDS);
        struct tm parts;
        gmtime_r(&local, &parts);
        snprintf(text, sizeof(text), "%s | %02d.%02d", network_word(),
                 parts.tm_mon + 1, parts.tm_mday);
    } else {
        snprintf(text, sizeof(text), "%s | --.--", network_word());
    }
    uint32_t background = UI_SKY;
    if (s_network_state == PDKPASS_NETWORK_OFFLINE) {
        background = UI_RED;
    } else if ((!s_state.season_complete || s_state.home_browsing) &&
               s_state.selected_race < s_season.race_count) {
        background = theme_for_race(&s_season.races[s_state.selected_race]).top;
    }
    set_status(text, background);
}

static void update_progress(lv_obj_t *segments_out[6], size_t current, size_t total,
                            bool create)
{
    // Fixed across circuit themes: red through orange to pale yellow.
    static const uint32_t colors[] = {
        UI_RED, 0xED652B, 0xF28C28, 0xF8B326, UI_YELLOW, 0xFFE66A,
    };
    const int segments = 6;
    const int gap = 3;
    const int width = (184 - gap * (segments - 1)) / segments;
    int filled = total > 0U ? (int)(((current + 1U) * segments + total - 1U) /
                                   total) : 0;
    int x = 13;
    for (int i = 0; i < segments; i++) {
        uint32_t color = i < filled ? colors[i] : UI_PAPER;
        if (create) {
            segments_out[i] = make_card(s_content, x, 168, width, 9, color, 2);
        } else {
            lv_obj_set_style_bg_color(segments_out[i], lv_color_hex(color), 0);
        }
        x += width + gap;
    }
}

// Offline calendars contain only three published session times. Do not infer
// missing practice/sprint times; complete discovered schedules take precedence.
static int64_t home_calendar_start(const char *line)
{
    return pdkpass_ui_calendar_session_start(s_season.year, line);
}

static bool read_round_sessions(size_t race_index, pdkpass_detail_session_t *sessions,
                                uint32_t *mask)
{
    if (race_index >= s_season.race_count) return false;
    const pdkpass_race_t *race = &s_season.races[race_index];
    int32_t meeting_key = race->meeting_key;
    pdkpass_result_metadata_t results[PDKPASS_SESSION_COUNT];
    if (!pdkpass_results_round_metadata(race_index, s_season.year, &meeting_key, results)) {
        s_schedule_retry = true;
        return false;
    }
    pdkpass_reminder_entry_t entries[PDKPASS_SESSION_COUNT] = {0};
    pdkpass_reminder_round_schedule(s_season.year, meeting_key, entries);
    if (entries[0].session_key < 0) {
        s_schedule_retry = true;
        return false;
    }
    if (sessions) {
        memset(sessions, 0, PDKPASS_SESSION_COUNT * sizeof(*sessions));
        pdkpass_session_kind_t middle = detail_middle_session(race);
        if (!entries[PDKPASS_SESSION_FP1].session_key)
            sessions[PDKPASS_SESSION_FP1].start_utc = home_calendar_start(race->session_one_cn);
        if (!entries[middle].session_key)
            sessions[middle].start_utc = home_calendar_start(race->session_two_cn);
        if (!entries[PDKPASS_SESSION_RACE].session_key)
            sessions[PDKPASS_SESSION_RACE].start_utc = home_calendar_start(race->race_cn);
    }
    uint32_t observed = 0;
    for (unsigned kind = 0; kind < PDKPASS_SESSION_COUNT; kind++) {
        const pdkpass_reminder_entry_t *entry = &entries[kind];
        bool scheduled = entry->session_key > 0;
        const pdkpass_result_metadata_t *result = &results[kind];
        pdkpass_result_status_t status = result->status;
        if (scheduled && result->session_key > 0 && result->session_key != entry->session_key)
            status = PDKPASS_RESULT_UNKNOWN;
        if (scheduled || status != PDKPASS_RESULT_UNKNOWN) observed |= 1U << kind;
        if (!sessions) continue;
        pdkpass_detail_session_t *session = &sessions[kind];
        if (scheduled) session->start_utc = entry->start_utc;
        else if (result->start_utc > 0) session->start_utc = result->start_utc;
        session->cancelled = status == PDKPASS_RESULT_CANCELLED ||
                             (scheduled && (entry->flags & PDKPASS_REMINDER_CANCELLED));
        session->result_ready = status == PDKPASS_RESULT_READY && !session->cancelled;
        if (status != PDKPASS_RESULT_UNKNOWN) session->end_utc = result->end_utc;
    }
    if (mask) *mask = pdkpass_round_session_mask(race->session_two_cn, observed);
    return true;
}

static int64_t home_next_session(char *output, size_t capacity)
{
    if (!s_time_valid) {
        snprintf(output, capacity, "SYNC CLOCK");
        return 0;
    }
    const pdkpass_race_t *race = &s_season.races[s_state.selected_race];
    pdkpass_detail_session_t sessions[PDKPASS_SESSION_COUNT];
    uint32_t mask;
    if (!read_round_sessions(s_state.selected_race, sessions, &mask)) {
        snprintf(output, capacity, "LOADING SCHEDULE");
        return 0;
    }
    int64_t now = (int64_t)time(NULL);
    pdkpass_session_kind_t next = PDKPASS_SESSION_COUNT;
    int64_t start = 0;
    bool complete = true;
    for (unsigned kind = 0; kind < PDKPASS_SESSION_COUNT; kind++) {
        if (!(mask & (1U << kind))) continue;
        const pdkpass_detail_session_t *session = &sessions[kind];
        if (session->cancelled || session->result_ready) continue;
        if (!session->start_utc) complete = false;
        if (session->start_utc <= now) continue;
        if (!start || session->start_utc < start) {
            next = kind;
            start = session->start_utc;
        }
    }
    if (next == PDKPASS_SESSION_COUNT) {
        snprintf(output, capacity, "%s", complete || now >= race->switch_at_utc
                                         ? "COMPLETED" : "SCHEDULE TBD");
        return 0;
    }
    time_t local = (time_t)(start + BEIJING_OFFSET_SECONDS);
    struct tm tm;
    gmtime_r(&local, &tm);
    snprintf(output, capacity, "%s %02d:%02d CST",
             detail_session_short_label(next), tm.tm_hour, tm.tm_min);
    return start;
}

static void render_home(void)
{
    if (s_network_state == PDKPASS_NETWORK_SETUP) {
        render_wifi_setup();
        return;
    }
    if ((s_state.season_complete && !s_state.home_browsing) ||
        s_state.selected_race >= s_season.race_count) {
        render_season_complete();
        return;
    }

    const pdkpass_race_t *race = &s_season.races[s_state.selected_race];
    pdkpass_theme_t theme = theme_for_race(race);
    memset(&s_team_standings, 0, sizeof(s_team_standings));
    pdkpass_season_team_snapshot(&s_team_standings);
    char title[20];
    title_for_season(title, sizeof(title), "PDKPASS");
    set_title(title);
    update_home_status();
    ui_pixel_screen_set_theme(s_screen, theme.top, theme.bottom);

    char round[8];
    snprintf(round, sizeof(round), "R%u", race->round);
    const char *circuit_name = circuit_display_name(race->circuit);
    lv_point_t circuit_size;
    lv_text_get_size(&circuit_size, circuit_name, &lv_font_unscii_16,
                     0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
    bool small_circuit = circuit_size.x > INNER_W - 6;

    char weekend[20];
    pdkpass_format_home_weekend(race->weekend, weekend, sizeof(weekend));
    lv_point_t weekend_size;
    lv_text_get_size(&weekend_size, weekend, &lv_font_unscii_16, 0, 0,
                     LV_COORD_MAX, LV_TEXT_FLAG_NONE);
    const int date_width = INNER_W - 6;
    int logical_width = weekend_size.x > date_width ? weekend_size.x : date_width;

    char race_time[22];
    int64_t next_start = home_next_session(race_time, sizeof(race_time));
    snprintf(s_home_session_text, sizeof(s_home_session_text), "%s", race_time);
    if (s_clock_timer && s_time_valid) {
        int64_t now = (int64_t)time(NULL);
        int64_t deadline = pdkpass_schedule_next_check(now, s_season.races,
                                                      s_season.race_count);
        if (next_start > now && next_start < deadline) deadline = next_start;
        uint64_t delay = deadline > now ? (uint64_t)(deadline - now) * 1000U : 1000U;
        lv_timer_set_period(s_clock_timer, delay > UINT32_MAX ? UINT32_MAX : (uint32_t)delay);
        lv_timer_reset(s_clock_timer);
    }
    char page[20];
    snprintf(page, sizeof(page), "%u / %u",
             (unsigned)(s_state.selected_race + 1U),
             (unsigned)s_season.race_count);

    if (!s_home_view.ready) {
        content_reset(theme.top, theme.bottom);
        s_home_view.round = make_zoom_label(s_content, round, 0, 3, INNER_W, 0xFFFFFF);
        s_home_view.country = make_fit_zoom_label(s_content, race->country, 0, 35, INNER_W, UI_PAPER);
        s_home_view.circuit = make_center_label(s_content, circuit_name, 0, 73, INNER_W,
                                                small_circuit ? &lv_font_unscii_8 : &lv_font_unscii_16,
                                                0xFFFFFF);
        s_home_view.date = make_label(s_content, weekend,
            (INNER_W - logical_width) / 2, 94, logical_width,
            &lv_font_unscii_16, UI_PAPER);
        lv_obj_set_style_text_align(s_home_view.date, LV_TEXT_ALIGN_CENTER, 0);
        s_home_view.race_card = make_card(s_content, 8, 113, 194, 27, race->accent, 3);
        s_home_view.race_time = make_medium_label(s_home_view.race_card, race_time, 0, -2, 188,
                                                  contrast_color(race->accent));
        s_home_view.page = make_center_label(s_content, page, 0, 146, INNER_W,
                                             &lv_font_unscii_16, UI_PAPER);
        update_progress(s_home_view.progress, s_state.selected_race, s_season.race_count, true);
        s_home_view.ready = true;
    } else {
        set_gradient(s_content, theme.top, theme.bottom);
        lv_label_set_text(s_home_view.round, round);
        update_fit_zoom_label(s_home_view.country, race->country, 0, 35, INNER_W, UI_PAPER);
        lv_label_set_text(s_home_view.circuit, circuit_name);
        lv_obj_set_style_text_font(s_home_view.circuit,
            small_circuit ? &pdkpass_body_font : &lv_font_unscii_16, 0);
        lv_obj_set_y(s_home_view.circuit, small_circuit ? 71 : 73);
        lv_label_set_text(s_home_view.date, weekend);
        lv_obj_set_pos(s_home_view.date, (INNER_W - logical_width) / 2, 94);
        lv_obj_set_width(s_home_view.date, logical_width);
        lv_obj_set_style_bg_color(s_home_view.race_card, lv_color_hex(race->accent), 0);
        update_medium_label(s_home_view.race_time, race_time, 0, -2, 188,
                            contrast_color(race->accent));
        lv_label_set_text(s_home_view.page, page);
        update_progress(s_home_view.progress, s_state.selected_race, s_season.race_count, false);
    }
    // Fit complete cross-month dates without clipping or reducing glyph height.
    lv_obj_set_style_transform_pivot_x(s_home_view.date, logical_width / 2, 0);
    lv_obj_set_style_transform_scale_x(s_home_view.date,
        ui_pixel_fit_scale(logical_width, date_width, 256), 0);
    set_hint("UP/DN:RACE OK:VIEW");
}

static bool update_list_selection(int page, size_t start, size_t selected,
                                   size_t count)
{
    if (s_list_page != page || s_list_start != start || !s_list_footer) return false;
    for (size_t row = 0; row < STANDINGS_ROWS; row++) {
        lv_obj_t *card = s_list_rows[row];
        if (!card || start + row >= count) continue;
        size_t index = start + row;
        if (index != selected && index != s_list_selected) continue;
        uint32_t accent = page == PDKPASS_PAGE_CALENDAR
            ? s_season.races[index].accent
            : page == PDKPASS_PAGE_TEAM_STANDINGS ? s_team_standings.teams[index].accent
                                                : s_season.drivers[index].accent;
        uint32_t bg = index == selected ? accent : UI_PAPER;
        uint32_t ink = index == selected ? contrast_color(bg) : UI_INK;
        lv_obj_set_style_bg_color(card, lv_color_hex(bg), 0);
        for (uint32_t child = 0; child < lv_obj_get_child_count(card); child++) {
            lv_obj_set_style_text_color(lv_obj_get_child(card, child), lv_color_hex(ink), 0);
        }
    }
    if (page == PDKPASS_PAGE_CALENDAR && selected < count) {
        const pdkpass_race_t *race = &s_season.races[selected];
        pdkpass_theme_t theme = theme_for_race(race);
        ui_pixel_screen_set_theme(s_screen, theme.top, theme.bottom);
        set_gradient(s_content, theme.top, theme.bottom);
        char status[28];
        snprintf(status, sizeof(status), "SEASON | %u RACES", (unsigned)count);
        set_status(status, race->accent);
        lv_label_set_text_fmt(s_list_footer, "%u / %u", (unsigned)(selected + 1U), (unsigned)count);
    } else if (page == PDKPASS_PAGE_TEAM_STANDINGS && selected < count) {
        lv_label_set_text_fmt(s_list_footer, "%u / %u", (unsigned)(selected + 1U), (unsigned)count);
    } else if (selected < count) {
        lv_label_set_text(s_list_footer, s_season.drivers[selected].team);
    }
    s_list_selected = selected;
    return true;
}

static void render_calendar(void)
{
    size_t start = (s_state.selected_race / CALENDAR_ROWS) * CALENDAR_ROWS;
    if (update_list_selection(PDKPASS_PAGE_CALENDAR, start, s_state.selected_race,
                              s_season.race_count)) return;
    const pdkpass_race_t *selected = s_state.selected_race < s_season.race_count
                                         ? &s_season.races[s_state.selected_race]
                                         : NULL;
    pdkpass_theme_t theme = selected ? theme_for_race(selected)
                                     : (pdkpass_theme_t){ UI_SKY, UI_SKY_DARK };
    char title[20];
    title_for_season(title, sizeof(title), "CALENDAR");
    set_title(title);
    char status[28];
    snprintf(status, sizeof(status), "SEASON | %u RACES",
             (unsigned)s_season.race_count);
    set_status(status, selected ? selected->accent : theme.top);
    ui_pixel_screen_set_theme(s_screen, theme.top, theme.bottom);
    content_reset(theme.top, theme.bottom);

    make_center_label(s_content, "SEASON CALENDAR", 0, 3, INNER_W,
                      &lv_font_unscii_8, 0xFFFFFF);
    for (size_t row = 0; row < CALENDAR_ROWS; row++) {
        size_t index = start + row;
        if (index >= s_season.race_count) break;
        const pdkpass_race_t *race = &s_season.races[index];
        bool selected = index == s_state.selected_race;
        uint32_t bg = selected ? race->accent : UI_PAPER;
        uint32_t ink = selected ? contrast_color(bg) : UI_INK;
        int y = 21 + (int)row * 28;
        lv_obj_t *card = make_card(s_content, 1, y, 208, 25, bg, 2);
        s_list_rows[row] = card;
        char line[64];
        snprintf(line, sizeof(line), "%02u %s  %s", race->round,
                 race->country, race->weekend);
        lv_point_t size;
        lv_text_get_size(&size, line, &pdkpass_body_font, 0, 0,
                         LV_COORD_MAX, LV_TEXT_FLAG_NONE);
        // Preserve the full weekend (including cross-month dates) on one
        // line. Fit horizontally only; keep the enlarged glyph height.
        int scale = size.x > 192 ? 192 * 256 / size.x : 256;
        lv_obj_t *label = make_label(card, line, 6, 7, size.x,
                                     &lv_font_unscii_8, ink);
        lv_obj_set_style_transform_pivot_x(label, 0, 0);
        lv_obj_set_style_transform_scale_x(label, scale, 0);
    }
    char page[20];
    snprintf(page, sizeof(page), "%u / %u",
             (unsigned)(s_state.selected_race + 1U),
             (unsigned)s_season.race_count);
    s_list_footer = make_center_label(s_content, page, 0, 165, INNER_W,
                      &lv_font_unscii_8, UI_PAPER);
    s_list_page = PDKPASS_PAGE_CALENDAR;
    s_list_start = start;
    s_list_selected = s_state.selected_race;
    set_hint("UP/DN OK:VIEW HOLD:HOME");
}

static void render_standings(void)
{
    size_t start = (s_state.selected_driver / STANDINGS_ROWS) *
                   STANDINGS_ROWS;
    if (update_list_selection(PDKPASS_PAGE_STANDINGS, start, s_state.selected_driver,
                              s_season.driver_count)) return;
    char title[20];
    title_for_season(title, sizeof(title), "STANDINGS");
    set_title(title);
    char status[32];
    snprintf(status, sizeof(status), "POINTS | %s",
             s_season.standings_as_of);
    set_status(status, UI_RED);
    content_reset(0x17202A, 0x263743);

    if (s_season.driver_count == 0U) {
        make_zoom_label(s_content, "POINTS", 0, 34, INNER_W, UI_YELLOW);
        make_center_label(s_content, "CONNECT TO UPDATE", 0, 91,
                          INNER_W, &lv_font_unscii_8, UI_PAPER);
        make_center_label(s_content, "DRIVER DATA PENDING", 0, 115,
                          INNER_W, &lv_font_unscii_8, UI_PAPER);
        set_hint("UP/DN OK:SYNC HOLD:HOME");
        return;
    }

    for (size_t row = 0; row < STANDINGS_ROWS; row++) {
        size_t index = start + row;
        if (index >= s_season.driver_count) break;
        const pdkpass_driver_t *driver = &s_season.drivers[index];
        bool selected = index == s_state.selected_driver;
        uint32_t bg = selected ? driver->accent : UI_PAPER;
        uint32_t ink = selected ? contrast_color(bg) : UI_INK;
        int y = 5 + (int)row * 30;
        lv_obj_t *card = make_card(s_content, 1, y, 208, 28, bg, 2);
        s_list_rows[row] = card;
        char position[5];
        char points[8];
        snprintf(position, sizeof(position), "%02u", driver->position);
        if (driver->points_tenths % 10U == 0U) {
            snprintf(points, sizeof(points), "%u",
                     driver->points_tenths / 10U);
        } else {
            snprintf(points, sizeof(points), "%u.%u",
                     driver->points_tenths / 10U,
                     driver->points_tenths % 10U);
        }
        make_label(card, position, 6, 8, 22, &lv_font_unscii_8, ink);
        make_label(card, driver->name, 32, 8, 120,
                   &lv_font_unscii_8, ink);
        lv_obj_t *score = make_label(card, points, 156, 8, 42,
                                     &lv_font_unscii_8, ink);
        lv_obj_set_style_text_align(score, LV_TEXT_ALIGN_RIGHT, 0);
    }
    const pdkpass_driver_t *selected =
        &s_season.drivers[s_state.selected_driver];
    s_list_footer = make_center_label(s_content, selected->team, 0, 165, INNER_W,
                      &lv_font_unscii_8, UI_PAPER);
    s_list_page = PDKPASS_PAGE_STANDINGS;
    s_list_start = start;
    s_list_selected = s_state.selected_driver;
    set_hint("UP/DN OK:SYNC HOLD:HOME");
}

static void render_team_standings(void)
{
    size_t start = (s_state.selected_team / STANDINGS_ROWS) *
                   STANDINGS_ROWS;
    if (update_list_selection(PDKPASS_PAGE_TEAM_STANDINGS, start, s_state.selected_team,
                              s_team_standings.count)) return;
    char title[20];
    title_for_season(title, sizeof(title), "TEAM POINTS");
    set_title(title);
    char status[32];
    snprintf(status, sizeof(status), "POINTS | %s",
             s_team_standings.as_of);
    set_status(status, UI_RED);
    content_reset(0x17202A, 0x263743);

    if (s_team_standings.count == 0U) {
        make_zoom_label(s_content, "POINTS", 0, 34, INNER_W, UI_YELLOW);
        make_center_label(s_content, "CONNECT TO UPDATE", 0, 91,
                          INNER_W, &lv_font_unscii_8, UI_PAPER);
        make_center_label(s_content, "TEAM DATA PENDING", 0, 115,
                          INNER_W, &lv_font_unscii_8, UI_PAPER);
        set_hint("UP/DN OK:SYNC HOLD:HOME");
        return;
    }

    for (size_t row = 0; row < STANDINGS_ROWS; row++) {
        size_t index = start + row;
        if (index >= s_team_standings.count) break;
        const pdkpass_team_t *driver = &s_team_standings.teams[index];
        bool selected = index == s_state.selected_team;
        uint32_t bg = selected ? driver->accent : UI_PAPER;
        uint32_t ink = selected ? contrast_color(bg) : UI_INK;
        int y = 5 + (int)row * 30;
        lv_obj_t *card = make_card(s_content, 1, y, 208, 28, bg, 2);
        s_list_rows[row] = card;
        char position[5];
        char points[8];
        snprintf(position, sizeof(position), "%02u", driver->position);
        if (driver->points_tenths % 10U == 0U) {
            snprintf(points, sizeof(points), "%u",
                     driver->points_tenths / 10U);
        } else {
            snprintf(points, sizeof(points), "%u.%u",
                     driver->points_tenths / 10U,
                     driver->points_tenths % 10U);
        }
        make_label(card, position, 6, 8, 22, &lv_font_unscii_8, ink);
        make_fit_body_label(card, driver->name, 32, 6, 120, ink);
        lv_obj_t *score = make_label(card, points, 156, 8, 42,
                                     &lv_font_unscii_8, ink);
        lv_obj_set_style_text_align(score, LV_TEXT_ALIGN_RIGHT, 0);
    }
    char page[20];
    snprintf(page, sizeof(page), "%u / %u", (unsigned)(s_state.selected_team + 1U),
             (unsigned)s_team_standings.count);
    s_list_footer = make_center_label(s_content, page, 0, 165, INNER_W,
                                      &lv_font_unscii_8, UI_PAPER);
    s_list_page = PDKPASS_PAGE_TEAM_STANDINGS;
    s_list_start = start;
    s_list_selected = s_state.selected_team;
    set_hint("UP/DN OK:SYNC HOLD:HOME");
}

static size_t build_track_points(const char *circuit)
{
    static const uint8_t fallback[] = {
        37, 12, 59, 4, 109, 4, 153, 12, 168, 30,
        153, 50, 104, 57, 56, 51, 37, 31, 37, 12,
    };
    pdkpass_track_geometry_t geometry;
    if (!pdkpass_track_get(circuit, &geometry)) {
        geometry.xy = fallback;
        geometry.point_count = sizeof(fallback) / 2U;
    }
    if (geometry.point_count > sizeof(s_track_points) / sizeof(s_track_points[0])) {
        geometry.point_count = sizeof(s_track_points) / sizeof(s_track_points[0]);
    }
    for (size_t i = 0; i < geometry.point_count; i++) {
        s_track_points[i].x = geometry.xy[i * 2U];
        s_track_points[i].y = geometry.xy[i * 2U + 1U];
    }
    return geometry.point_count;
}

static void add_track_outline(lv_obj_t *parent, const char *circuit)
{
    size_t point_count = build_track_points(circuit);
    lv_obj_t *line = lv_line_create(parent);
    lv_line_set_points_mutable(line, s_track_points, point_count);
    lv_obj_set_pos(line, 7, 3);
    const pdkpass_track_info_t *track = pdkpass_track_find(circuit);
    // Leave room between Sakhir's parallel straights and tight hairpins.
    lv_obj_set_style_line_width(line,
        track && strcmp(track->id, "sakhir") == 0 ? 2 : 4, 0);
    lv_obj_set_style_line_color(line, lv_color_hex(UI_PAPER), 0);
    lv_obj_set_style_line_rounded(line, false, 0);
}

static bool refresh_detail_sessions(void)
{
    const pdkpass_race_t *race = &s_season.races[s_state.selected_race];
    bool choose_default = s_detail_default_pending || s_detail_year != s_season.year ||
        s_detail_meeting != race->meeting_key || s_detail_race != s_state.selected_race;
    pdkpass_detail_session_t pending[PDKPASS_SESSION_COUNT];
    uint32_t mask;
    if (!read_round_sessions(s_state.selected_race, pending, &mask)) return false;
    memcpy(s_detail_sessions, pending, sizeof(pending));
    pdkpass_state_set_detail_sessions(&s_state, mask, s_detail_sessions,
                                      choose_default, s_time_valid, (int64_t)time(NULL));
    s_detail_default_pending = false;
    s_detail_year = s_season.year;
    s_detail_meeting = race->meeting_key;
    s_detail_race = s_state.selected_race;
    return true;
}

static void render_detail(void)
{
    if (s_state.selected_race >= s_season.race_count) return;
    if (!refresh_detail_sessions()) return;
    const pdkpass_race_t *race = &s_season.races[s_state.selected_race];
    pdkpass_theme_t theme = theme_for_race(race);

    bool same_track = s_list_page == PDKPASS_PAGE_RACE_DETAIL &&
                      s_detail_view.ready &&
                      s_detail_view.year == s_season.year &&
                      s_detail_view.race_index == s_state.selected_race &&
                      s_detail_view.circuit_length_m == race->circuit_length_m &&
                      s_detail_view.laps == race->laps;
    if (!same_track) {
        ui_pixel_screen_set_round_title(s_screen,
                                        circuit_display_name(race->circuit),
                                        race->round);
        char status[32];
        pdkpass_race_gp_title(s_season.year, race, status, sizeof(status));
        set_status(status, race->accent);
        show_status_flags();
        ui_pixel_screen_set_theme(s_screen, theme.top, theme.bottom);
        content_reset(theme.top, theme.bottom);

        lv_obj_t *track = make_card(s_content, 1, 1, 208, 69, theme.top, 3);
        set_gradient(track, theme.top, theme.bottom);
        add_track_outline(track, race->circuit);

        char distance[18];
        char laps[16];
        if (race->circuit_length_m > 0U) {
            snprintf(distance, sizeof(distance), "%u.%03u KM",
                     race->circuit_length_m / 1000,
                     race->circuit_length_m % 1000);
        } else {
            snprintf(distance, sizeof(distance), "-- KM");
        }
        if (race->laps > 0U) snprintf(laps, sizeof(laps), "%u LAPS", race->laps);
        else snprintf(laps, sizeof(laps), "-- LAPS");
        lv_obj_t *distance_card = make_card(s_content, 1, 74, 101, 30,
                                            theme.bottom, 3);
        lv_obj_t *laps_card = make_card(s_content, 108, 74, 101, 30,
                                        theme.bottom, 3);
        make_medium_label(distance_card, distance, 0, 0, 95, 0xFFFFFF);
        make_medium_label(laps_card, laps, 0, 0, 95, 0xFFFFFF);

        for (size_t slot = 0; slot < PDKPASS_DETAIL_ROWS; slot++) {
            lv_obj_t *row = make_card(s_content, 1, 109 + (int)slot * 22,
                                      208, 21, UI_PAPER, 2);
            lv_obj_t *name = make_label(row, "", 8, 4, 50, &lv_font_unscii_8, UI_INK);
            lv_obj_set_style_text_align(name, LV_TEXT_ALIGN_LEFT, 0);
            // The formatter reserves five name characters and one separator.
            // Center dates and shorter states within the same information column.
            lv_obj_t *info = make_label(row, "", 68, 4, 130, &lv_font_unscii_8, UI_INK);
            lv_obj_set_style_text_align(info, LV_TEXT_ALIGN_CENTER, 0);
            s_detail_view.rows[slot] = row;
            s_detail_view.names[slot] = name;
            s_detail_view.infos[slot] = info;
        }
        s_detail_view.empty_label = make_center_label(s_content, "", 1, 132, 208,
                                                      &lv_font_unscii_8,
                                                      contrast_color(theme.bottom));
        s_detail_view.ready = true;
        s_detail_view.year = s_season.year;
        s_detail_view.race_index = s_state.selected_race;
        s_detail_view.circuit_length_m = race->circuit_length_m;
        s_detail_view.laps = race->laps;
        s_list_page = PDKPASS_PAGE_RACE_DETAIL;
    }

    size_t selected = pdkpass_state_detail_index(&s_state);
    size_t page = selected < s_state.detail_count ? selected / PDKPASS_DETAIL_ROWS : 0;
    size_t start = page * PDKPASS_DETAIL_ROWS;
    for (size_t slot = 0; slot < PDKPASS_DETAIL_ROWS; slot++) {
        size_t i = start + slot;
        if (i < s_state.detail_count) {
            pdkpass_session_kind_t session = s_state.detail_sessions[i];
            char line[PDKPASS_SESSION_LINE_LEN];
            detail_session_line(session, line, sizeof(line));
            uint32_t bg = i == selected ? UI_YELLOW : UI_PAPER;
            lv_obj_remove_flag(s_detail_view.rows[slot], LV_OBJ_FLAG_HIDDEN);
            lv_obj_set_style_bg_color(s_detail_view.rows[slot], lv_color_hex(bg), 0);
            lv_label_set_text(s_detail_view.names[slot], detail_session_short_label(session));
            lv_label_set_text(s_detail_view.infos[slot], line + 6);
        } else {
            // 隐藏多余槽位时同步清空文本，避免按文本扫描控件树命中旧分页残留内容。
            lv_label_set_text(s_detail_view.names[slot], "");
            lv_label_set_text(s_detail_view.infos[slot], "");
            lv_obj_add_flag(s_detail_view.rows[slot], LV_OBJ_FLAG_HIDDEN);
        }
    }
    if (!s_state.detail_count) {
        lv_label_set_text(s_detail_view.empty_label, "NO SESSIONS");
        lv_obj_remove_flag(s_detail_view.empty_label, LV_OBJ_FLAG_HIDDEN);
        set_hint("HOLD:BACK");
    } else {
        lv_label_set_text(s_detail_view.empty_label, "");
        lv_obj_add_flag(s_detail_view.empty_label, LV_OBJ_FLAG_HIDDEN);
        set_hint("UP/DN OK:VIEW HOLD:BACK");
    }
}

static void render_results(void)
{
    if (s_state.selected_race >= s_season.race_count) return;
    const pdkpass_race_t *race = &s_season.races[s_state.selected_race];
    pdkpass_detail_session_t sessions[PDKPASS_SESSION_COUNT];
    uint32_t mask;
    if (!read_round_sessions(s_state.selected_race, sessions, &mask)) return;
    pdkpass_state_set_sessions(&s_state, mask);
    const pdkpass_detail_session_t *session = s_state.selected_session < PDKPASS_SESSION_COUNT
        ? &sessions[s_state.selected_session] : NULL;
    pdkpass_result_snapshot_t result;
    bool ready = session && session->result_ready;
    if (ready && !pdkpass_results_get(s_state.selected_race, s_state.selected_session, &result)) {
        s_schedule_retry = true;
        return;
    }
    ui_pixel_screen_set_round_title(s_screen, race->country, race->round);
    pdkpass_theme_t theme = theme_for_race(race);
    uint32_t ink = readable_text_color(theme.top);
    uint32_t notice_ink = has_text_contrast(theme.top, UI_YELLOW) &&
                          has_text_contrast(theme.bottom, UI_YELLOW) ? UI_YELLOW : ink;
    ui_pixel_screen_set_theme(s_screen, theme.top, theme.bottom);
    if (!session) {
        content_reset(theme.top, theme.bottom);
        set_status("SESSIONS", race->accent);
        make_medium_label(s_content, "NO SESSIONS", 0, 42, INNER_W, notice_ink);
        make_medium_label(s_content, "CHECK SCHEDULE", 0, 95, INNER_W, ink);
        set_hint("UP/DN OK:SYNC HOLD:BACK");
        return;
    }
    set_status(pdkpass_session_label(s_state.selected_session), race->accent);

    if (!ready || result.status != PDKPASS_RESULT_READY) {
        bool online = s_network_state == PDKPASS_NETWORK_ONLINE;
        const char *state = online ? "SYNC PENDING" : "CONNECT TO UPDATE";
        const char *detail = "NO RESULT CACHED";
        const char *note = online ? "AUTO RETRY ENABLED" : "NETWORK: RETRY";
        if (session->cancelled) {
            state = "SESSION CANCELLED";
            detail = "NO CLASSIFICATION";
            note = "";
        } else if (!s_time_valid) {
            state = "SYNC CLOCK";
            detail = "CONNECT FOR TIME";
            note = "NETWORK: RETRY";
        } else if (session->end_utc > 0) {
            if (!pdkpass_session_result_due((int64_t)time(NULL),
                                            session->end_utc)) {
                state = "RESULT PENDING";
                detail = "SYNC AFTER SESSION";
                note = "SYNC ABOUT +30 MIN";
            } else {
                // Metadata is known, but a completed session's missing podium
                // is a download/retry state, not a future result.
                detail = "RESULT NOT DOWNLOADED";
            }
        } else {
            // Persisted session metadata omits end times until rediscovery.
            detail = "CHECKING SESSION TIME";
        }
        const int row_step = 44;
        const int first_y = (INNER_H - pdkpass_body_font.line_height) / 2 - row_step;
        if (s_results_view.mode != RESULTS_VIEW_NOTICE) {
            content_reset(theme.top, theme.bottom);
            s_results_view.notices[0] = make_medium_label(s_content, state, 0, 0, INNER_W, notice_ink);
            s_results_view.notices[1] = make_medium_label(s_content, detail, 0, 0, INNER_W, ink);
            s_results_view.notices[2] = make_center_label(s_content, note, 0, 0, INNER_W, &lv_font_unscii_8, ink);
            for (size_t i = 0; i < 3; i++)
                lv_obj_set_y(s_results_view.notices[i], first_y + (int)i * row_step);
            s_results_view.mode = RESULTS_VIEW_NOTICE;
        } else {
            set_gradient(s_content, theme.top, theme.bottom);
            update_medium_label(s_results_view.notices[0], state, 0, 0, INNER_W, notice_ink);
            update_medium_label(s_results_view.notices[1], detail, 0, 0, INNER_W, ink);
            lv_label_set_text(s_results_view.notices[2], note);
            lv_obj_set_style_text_color(s_results_view.notices[2], lv_color_hex(ink), 0);
            for (size_t i = 0; i < 3; i++)
                lv_obj_set_y(s_results_view.notices[i], first_y + (int)i * row_step);
        }
    } else {
        if (s_results_view.mode != RESULTS_VIEW_PODIUM) {
            content_reset(theme.top, theme.bottom);
            for (size_t i = 0; i < PDKPASS_PODIUM_SIZE; i++) {
                lv_obj_t *row = make_card(s_content, 2, 7 + (int)i * 55,
                                          206, 49, UI_PAPER, 3);
                s_results_view.cards[i] = row;
                s_results_view.positions[i] = make_label(row, "", 7, 5, 32, &lv_font_unscii_16, UI_INK);
                s_results_view.codes[i] = make_label(row, "", 7, 27, 32, &lv_font_unscii_8, UI_INK);
                s_results_view.names[i] = make_fit_body_label(row, "", 45, 5, 153, UI_INK);
                s_results_view.teams[i] = make_fit_body_label(row, "", 45, 27, 153, UI_INK);
            }
            s_results_view.mode = RESULTS_VIEW_PODIUM;
        } else {
            set_gradient(s_content, theme.top, theme.bottom);
        }
        for (size_t i = 0; i < PDKPASS_PODIUM_SIZE; i++) {
            const pdkpass_podium_driver_t *driver = &result.podium[i];
            uint32_t background = result_driver_accent(driver, race->accent);
            uint32_t row_ink = contrast_color(background);
            uint32_t team_ink = result_team_text_color(driver->team,
                                                       background, row_ink);
            char position[4];
            char display_name[32];
            snprintf(position, sizeof(position), "P%u", driver->position);
            podium_display_name(driver, display_name, sizeof(display_name));
            lv_obj_set_style_bg_color(s_results_view.cards[i], lv_color_hex(background), 0);
            lv_label_set_text(s_results_view.positions[i], position);
            lv_obj_set_style_text_color(s_results_view.positions[i], lv_color_hex(row_ink), 0);
            lv_label_set_text(s_results_view.codes[i], driver->code);
            lv_obj_set_style_text_color(s_results_view.codes[i], lv_color_hex(row_ink), 0);
            update_fit_body_label(s_results_view.names[i], display_name, 153, row_ink);
            update_fit_body_label(s_results_view.teams[i], driver->team, 153, team_ink);
        }
    }
    set_hint("UP/DN OK:SYNC HOLD:BACK");
}

static void render_reminder(void)
{
    const pdkpass_race_t *race = NULL;
    for (size_t i = 0; i < s_season.race_count; i++) {
        if (s_season.races[i].round == s_reminder_alert.round) {
            race = &s_season.races[i];
            break;
        }
    }
    pdkpass_theme_t theme = theme_for_race(race);
    const pdkpass_track_info_t *track = race ? pdkpass_track_find(race->circuit) : NULL;
    uint32_t background = track ? track->background : theme.top;
    uint32_t accent = track ? track->accent :
                      (race ? race->accent : UI_YELLOW);
    bool same_color = accent == background;
    uint32_t card_color = same_color ? color_mix(accent, UI_PAPER, 55) : accent;
    uint32_t panel_color = same_color ? color_mix(background, UI_INK, 38) :
                           theme.bottom;

    // The normal page is rebuilt when the alert closes. Free its content
    // before creating the full-screen reminder so the LVGL pool stays small.
    content_reset(theme.top, theme.bottom);
    if (s_reminder_layer) lv_obj_delete(s_reminder_layer);
    s_reminder_layer = make_block(s_screen, 0, 0, 240, 320, background);
    set_gradient(s_reminder_layer, background, theme.bottom);

    make_block(s_reminder_layer, 4, 4, 232, 48, UI_INK);
    make_block(s_reminder_layer, 6, 7, 228, 44, background);
    make_block(s_reminder_layer, 10, 11, 220, 36, UI_RED);
    reminder_label(s_reminder_layer, "RACE ALERT", 29, 204,
                   &lv_font_unscii_16, 384, UI_PAPER);

    const char *circuit = race ? circuit_display_name(race->circuit) : "GRAND PRIX";
    reminder_label(s_reminder_layer, circuit, 75, 206,
                   &lv_font_unscii_16, 448, readable_text_color(background));
    char line[40];
    snprintf(line, sizeof(line), "ROUND %u", s_reminder_alert.round);
    reminder_label(s_reminder_layer, line, 101, 204,
                   &pdkpass_body_font, 256, readable_text_color(background));

    make_block(s_reminder_layer, 6, 115, 228, 114, UI_INK);
    make_block(s_reminder_layer, 10, 119, 216, 106, card_color);
    uint32_t card_ink = readable_text_color(card_color);
    reminder_label(s_reminder_layer, "STARTS IN", 134, 188,
                   &lv_font_unscii_16, 256, card_ink);
    make_block(s_reminder_layer, 31, 145, 174, 2, card_ink);
    int64_t remaining = s_reminder_alert.start_utc - (int64_t)time(NULL);
    if (remaining < 0) remaining = 0;
    snprintf(line, sizeof(line), "%ld", (long)((remaining + 59) / 60));
    reminder_label(s_reminder_layer, line, 177, 190,
                   &lv_font_unscii_16, 896, card_ink);
    reminder_label(s_reminder_layer, "MINUTES", 211, 188,
                   &lv_font_unscii_16, 256, card_ink);

    make_block(s_reminder_layer, 6, 232, 228, 52, UI_INK);
    make_block(s_reminder_layer, 10, 236, 220, 44, panel_color);
    uint32_t panel_ink = readable_text_color(panel_color);
    const char *names[] = {"PRACTICE 1", "PRACTICE 2", "PRACTICE 3",
        "SPRINT QUALIFYING", "SPRINT", "QUALIFYING", "RACE"};
    if (s_reminder_alert.kind < PDKPASS_SESSION_COUNT)
        reminder_label(s_reminder_layer, names[s_reminder_alert.kind], 250, 204,
                       &lv_font_unscii_16, 352, panel_ink);
    pdkpass_format_beijing_session("START", s_reminder_alert.start_utc, line, sizeof(line));
    char date_line[40];
    snprintf(date_line, sizeof(date_line), "%s CST", line + 6);
    reminder_label(s_reminder_layer, date_line, 270, 204,
                   &pdkpass_body_font, 256, panel_ink);

    make_block(s_reminder_layer, 4, 287, 232, 28, UI_INK);
    make_block(s_reminder_layer, 10, 291, 220, 20, UI_PAPER);
    reminder_label(s_reminder_layer, "ANY KEY TO DISMISS", 301, 206,
                   &pdkpass_body_font, 256, UI_INK);
}

static void update_key_sound_context(void)
{
    pdkpass_sound_defer_ok(s_idle_stage != 2 && !s_reminder_visible &&
        s_state.page == PDKPASS_PAGE_NETWORK && s_state.network_selection == 3U);
}

static void render(void)
{
    s_schedule_retry = false;
    update_key_sound_context();
    if (s_idle_stage == 2) { s_needs_render = true; return; }
    s_needs_render = false;
    if (s_reminder_visible) { render_reminder(); return; }
    if (s_reminder_layer) {
        lv_obj_delete(s_reminder_layer);
        s_reminder_layer = NULL;
    }
    // The home, calendar, detail and results pages choose their own circuit theme.
    // Resetting them to sky first invalidates the whole screen twice.
    bool circuit_theme = s_state.page == PDKPASS_PAGE_CALENDAR ||
                         s_state.page == PDKPASS_PAGE_RACE_DETAIL ||
                         s_state.page == PDKPASS_PAGE_RESULTS ||
                         (s_state.page == PDKPASS_PAGE_HOME &&
                          s_network_state != PDKPASS_NETWORK_SETUP &&
                          (!s_state.season_complete || s_state.home_browsing));
    if (!circuit_theme)
        ui_pixel_screen_set_theme(s_screen, UI_SKY, UI_SKY_DARK);
    switch (s_state.page) {
    case PDKPASS_PAGE_NETWORK: render_network_menu(); break;
    case PDKPASS_PAGE_NETWORK_PROGRESS: render_network_progress(); break;
    case PDKPASS_PAGE_NETWORK_CONFIRM: render_network_confirm(); break;
    case PDKPASS_PAGE_HOME:
        render_home();
        break;
    case PDKPASS_PAGE_CALENDAR:
        render_calendar();
        break;
    case PDKPASS_PAGE_TEAM_STANDINGS:
        render_team_standings();
        break;
    case PDKPASS_PAGE_STANDINGS:
        render_standings();
        break;
    case PDKPASS_PAGE_RACE_DETAIL:
        render_detail();
        break;
    case PDKPASS_PAGE_RESULTS:
        render_results();
        break;
    }
    update_manual_hint();
}

// Tiny 3x5 digits keep the compact battery silhouette, without loading a font.
// Draw after the level so each pixel contrasts with its actual background.
static void battery_draw_digits(lv_event_t *event)
{
    int soc = s_battery_soc;
    if (soc < 0) return;
    // Keep the drawing boundary explicit, including for the target compiler.
    if (soc > 100) soc = 100;
    static const uint8_t digits[10][5] = {
        {7, 5, 5, 5, 7}, {2, 6, 2, 2, 7}, {7, 1, 7, 4, 7},
        {7, 1, 7, 1, 7}, {5, 5, 7, 1, 1}, {7, 4, 7, 1, 7},
        {7, 4, 7, 5, 7}, {7, 1, 2, 2, 2}, {7, 5, 7, 5, 7},
        {7, 5, 7, 1, 7},
    };
    char text[4];
    snprintf(text, sizeof(text), "%d", soc);
    int length = (int)strlen(text);
    lv_area_t body, level;
    lv_obj_get_coords(s_battery, &body);
    lv_obj_get_coords(s_battery_fill, &level);
    int left = body.x1 + (23 - (length * 4 - 1)) / 2;
    uint32_t ink = soc <= 20 ? UI_RED : readable_text_color(s_status_background);
    uint32_t fill = ink;
    lv_draw_rect_dsc_t rect;
    lv_draw_rect_dsc_init(&rect);
    rect.bg_opa = LV_OPA_COVER;
    lv_layer_t *layer = lv_event_get_layer(event);
    for (int i = 0; i < length; ++i) {
        for (int y = 0; y < 5; ++y) {
            for (int x = 0; x < 3; ++x) {
                if (!(digits[text[i] - '0'][y] & (4 >> x))) continue;
                int px = left + i * 4 + x;
                int py = body.y1 + 3 + y;
                bool filled = soc > 0 && px >= level.x1 && px <= level.x2;
                rect.bg_color = lv_color_hex(filled ? contrast_color(fill) : ink);
                lv_area_t pixel = {px, py, px, py};
                lv_draw_rect(layer, &rect, &pixel);
            }
        }
    }
}

void pdkpass_ui_battery_update(int soc)
{
    if (!s_battery) return;
    int normalized = soc < 0 ? -1 : (soc > 100 ? 100 : soc);
    if (s_battery_soc == normalized &&
        s_battery_background == s_status_background) return;
    s_battery_soc = normalized;
    s_battery_background = s_status_background;
    uint32_t ink = readable_text_color(s_status_background);
    uint32_t fill = s_battery_soc >= 0 && s_battery_soc <= 20 ? UI_RED : ink;
    // A light interior separates the red warning from red page themes.
    // Keep the silhouette contrasted with the status bar, including at 0%.
    bool low = s_battery_soc >= 0 && s_battery_soc <= 20;
    lv_obj_set_style_bg_color(s_battery, lv_color_hex(UI_PAPER), 0);
    lv_obj_set_style_bg_opa(s_battery, low ? LV_OPA_COVER : LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_color(s_battery, lv_color_hex(ink), 0);
    lv_obj_set_style_bg_color(s_battery_tip, lv_color_hex(ink), 0);
    lv_obj_set_style_bg_color(s_battery_fill, lv_color_hex(fill), 0);
    int width = s_battery_soc > 0 ? (19 * s_battery_soc + 99) / 100 : 0;
    lv_obj_set_width(s_battery_fill, width > 0 ? width : 1);
    if (width) lv_obj_remove_flag(s_battery_fill, LV_OBJ_FLAG_HIDDEN);
    else lv_obj_add_flag(s_battery_fill, LV_OBJ_FLAG_HIDDEN);
    lv_obj_invalidate(s_battery);
}

bool pdkpass_ui_display_dark(void)
{
    return s_idle_stage == 2;
}

static void clock_tick(lv_timer_t *timer)
{
    if (!s_time_valid && !s_time_estimated) return;
    int64_t now = (int64_t)time(NULL);
    if (!s_time_valid) {
        // A restored clock can label the date, but cannot choose a new round.
        if (s_state.page == PDKPASS_PAGE_HOME) update_home_status();
        int64_t midnight = pdkpass_next_beijing_midnight(now);
        uint32_t delay_ms = midnight > now
            ? (uint32_t)(midnight - now) * 1000U : 1000U;
        lv_timer_set_period(timer ? timer : s_clock_timer, delay_ms);
        return;
    }
    size_t previous = s_state.season_complete ? s_season.race_count
                                              : s_state.home_race;
    size_t next = pdkpass_schedule_next_race(now, s_season.races,
                                             s_season.race_count);
    pdkpass_state_set_home_race(&s_state, next, s_season.race_count);
    if (s_state.page == PDKPASS_PAGE_HOME) {
        if (previous != next && !s_state.home_browsing) render();
        else {
            char line[22];
            line[0] = '\0';
            if (s_state.selected_race < s_season.race_count) home_next_session(line, sizeof(line));
            if (!s_state.season_complete && strcmp(line, s_home_session_text) != 0) render();
            else update_home_status();
        }
    }

    int64_t deadline = pdkpass_schedule_next_check(now, s_season.races,
                                                   s_season.race_count);
    if (s_state.page == PDKPASS_PAGE_HOME &&
        s_state.selected_race < s_season.race_count && !s_state.season_complete) {
        char line[22];
        int64_t session_start = home_next_session(line, sizeof(line));
        if (session_start > now && session_start < deadline) deadline = session_start;
    }
    uint64_t delay_ms = deadline > now ? (uint64_t)(deadline - now) * 1000U
                                       : 1000U;
    if (delay_ms > UINT32_MAX) delay_ms = UINT32_MAX;
    lv_timer_set_period(timer ? timer : s_clock_timer, (uint32_t)delay_ms);
}

static void update_network_label(void)
{
    if (s_state.page == PDKPASS_PAGE_HOME) update_home_status();
}

// The display dims after 30 seconds and turns off after 90 seconds. The next
// button event restores full brightness and is consumed as the wake gesture.
static void idle_tick(lv_timer_t *timer)
{
    if (s_reminder_visible) return;
    uint32_t elapsed = lv_tick_get() - s_last_activity;
    if (elapsed >= IDLE_OFF_SECONDS * 1000U) {
        bsp_lvgl_set_drawing(false);
        bsp_display_sleep(true);
        pdkpass_power_display(false);
        s_idle_stage = 2;
        update_key_sound_context();
        lv_timer_pause(s_sync_timer);
        if (s_state.page == PDKPASS_PAGE_HOME && s_state.home_browsing) {
            pdkpass_state_reset_home_race(&s_state, s_season.race_count);
            render();
        }
        lv_timer_pause(timer);
    } else if (elapsed >= IDLE_DIM_SECONDS * 1000U) {
        bsp_display_backlight(25);
        s_idle_stage = 1;
        lv_timer_set_period(timer, IDLE_OFF_SECONDS * 1000U - elapsed);
    } else {
        lv_timer_set_period(timer, IDLE_DIM_SECONDS * 1000U - elapsed);
    }
}

void pdkpass_ui_reminder_dismiss(void)
{
    if (!s_reminder_visible) return;
    s_reminder_visible = false;
    if (s_reminder_layer) {
        lv_obj_delete(s_reminder_layer);
        s_reminder_layer = NULL;
    }
    pdkpass_sound_reminder_stop();
    lv_timer_pause(s_reminder_timer);
    s_last_activity = s_reminder_previous_activity;
    if (s_reminder_was_dark) {
        bsp_lvgl_set_drawing(false);
        bsp_display_sleep(true);
        pdkpass_power_display(false);
        s_idle_stage = 2;
        lv_timer_pause(s_sync_timer);
        s_needs_render = true;
        lv_timer_pause(s_idle_timer);
    } else {
        bsp_display_backlight(100);
        render();
        idle_tick(s_idle_timer);
        if (s_idle_stage != 2) lv_timer_resume(s_idle_timer);
    }
}

static void reminder_timeout(lv_timer_t *timer)
{
    (void)timer;
    pdkpass_ui_reminder_dismiss();
}

void pdkpass_ui_reminder_show(const pdkpass_reminder_entry_t *alert)
{
    // A due reminder may have waited for the LVGL lock while ALERTS changed.
    if (!s_screen || !alert || !pdkpass_reminder_enabled()) return;
    if (!s_reminder_visible) {
        s_reminder_was_dark = s_idle_stage == 2;
        s_reminder_previous_activity = s_last_activity;
    }
    s_reminder_alert = *alert;
    s_reminder_visible = true;
    pdkpass_power_display(true);
    if (s_idle_stage != 2 || bsp_display_sleep(false) == ESP_OK) {
        bsp_lvgl_set_drawing(true);
        s_idle_stage = 0;
        update_key_sound_context();
        manual_sync_tick(NULL);
        lv_timer_reset(s_sync_timer);
        lv_timer_resume(s_sync_timer);
        bsp_display_backlight(100);
    } else {
        pdkpass_power_display(false);
    }
    lv_timer_pause(s_idle_timer);
    lv_timer_reset(s_reminder_timer);
    lv_timer_resume(s_reminder_timer);
    render();
    pdkpass_sound_reminder_play();
}

void pdkpass_ui_enter(bool battery_available)
{
    (void)battery_available;
    s_last_activity = lv_tick_get();
    s_idle_stage = 0;
    pdkpass_state_init(&s_state);
    s_detail_default_pending = true;
    if (!pdkpass_season_snapshot(&s_season)) {
        memset(&s_season, 0, sizeof(s_season));
    }

    memset(&s_team_standings, 0, sizeof(s_team_standings));
    pdkpass_season_team_snapshot(&s_team_standings);
    char title[20];
    title_for_season(title, sizeof(title), "PDKPASS");
    s_screen = ui_pixel_screen_create(title);
    s_status = ui_pixel_ticket_create(s_screen, STATUS_X, STATUS_Y,
                                      STATUS_W, STATUS_H, UI_SKY, true);
    s_network = make_center_label(s_status, "NET... | --.--", 5, 5, 180,
                           &lv_font_unscii_8, UI_PAPER);
    // Center in the gray content area only; exclude border and drop shadow.
    // The enlarged font's visible capitals need a one-pixel baseline offset
    // to share the battery's center (y=63), excluding the drop shadow.
    lv_obj_align(s_network, LV_ALIGN_LEFT_MID, 5, 1);
    s_battery = make_block(s_status, 188, 5, 23, 11, UI_SKY);
    lv_obj_set_style_radius(s_battery, 3, 0);
    lv_obj_set_style_bg_opa(s_battery, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(s_battery, 1, 0);
    lv_obj_align(s_battery, LV_ALIGN_LEFT_MID, 188, 0);
    s_battery_fill = make_block(s_battery, 1, 1, 19, 7, UI_PAPER);
    lv_obj_set_style_radius(s_battery_fill, 1, 0);
    lv_obj_add_event_cb(s_battery, battery_draw_digits, LV_EVENT_DRAW_POST_END, NULL);
    s_battery_tip = make_block(s_status, 212, 8, 2, 5, UI_PAPER);
    lv_obj_set_style_radius(s_battery_tip, 1, 0);
    lv_obj_align(s_battery_tip, LV_ALIGN_LEFT_MID, 212, 0);
    s_status_left = make_block(s_status, 5, 5, 13, 11, 0x009246);
    lv_obj_set_style_border_color(s_status_left, lv_color_hex(UI_INK), 0);
    lv_obj_set_style_border_width(s_status_left, 2, 0);
    lv_obj_add_flag(s_status_left, LV_OBJ_FLAG_HIDDEN);
    s_status_right = make_block(s_status, 200, 5, 13, 11, UI_RED);
    lv_obj_set_style_border_color(s_status_right, lv_color_hex(UI_INK), 0);
    lv_obj_set_style_border_width(s_status_right, 2, 0);
    lv_obj_add_flag(s_status_right, LV_OBJ_FLAG_HIDDEN);
    s_content = ui_pixel_panel_create(s_screen, CONTENT_X, CONTENT_Y,
                                      CONTENT_W, CONTENT_H, UI_SKY);
    s_hint_box = ui_pixel_ticket_create(s_screen, FOOTER_X, FOOTER_Y,
                                        FOOTER_W, FOOTER_H, UI_PAPER, true);
    // Reserve equal text margins inside the ticket border.
    s_hint = make_label(s_hint_box, "", FOOTER_TEXT_PAD, 9,
                        FOOTER_W - 6 - 2 * FOOTER_TEXT_PAD,
                        &lv_font_unscii_8, UI_INK);
    lv_obj_set_style_text_align(s_hint, LV_TEXT_ALIGN_CENTER, 0);

    render();
    pdkpass_ui_battery_update(-1);
    s_idle_timer = lv_timer_create(idle_tick, IDLE_DIM_SECONDS * 1000U, NULL);
    s_reminder_timer = lv_timer_create(reminder_timeout, 15000U, NULL);
    lv_timer_pause(s_reminder_timer);
    s_clock_timer = lv_timer_create(clock_tick, CLOCK_FALLBACK_PERIOD_MS, NULL);
    s_sync_timer = lv_timer_create(manual_sync_tick, 250U, NULL);
    lv_screen_load(s_screen);
}

static void show_manual_sync_rejection(pdkpass_manual_state_t state)
{
    s_sync_cooldown_until_us = 0;
    if (state == PDKPASS_MANUAL_COOLDOWN) {
        pdkpass_manual_status_t status;
        size_t race;
        bool ok = s_state.page == PDKPASS_PAGE_RESULTS
            ? pdkpass_results_manual_status(&race, &status) : pdkpass_season_manual_status(
                s_state.page == PDKPASS_PAGE_TEAM_STANDINGS
                    ? PDKPASS_POINTS_TEAMS : PDKPASS_POINTS_DRIVERS, &status);
        if (ok) s_sync_cooldown_until_us = status.cooldown_until_us;
    }
    const char *text = state == PDKPASS_MANUAL_OFFLINE ? "WIFI OFFLINE" :
        state == PDKPASS_MANUAL_BUSY ? "SYNC IN PROGRESS" :
        state == PDKPASS_MANUAL_COOLDOWN ? "PLEASE WAIT" :
        state == PDKPASS_MANUAL_NOT_READY ? "RESULT PENDING" : "SYNC FAILED";
    if (s_state.page == PDKPASS_PAGE_RESULTS &&
        s_state.selected_race < s_season.race_count) {
        snprintf(s_sync_reject_hint, sizeof(s_sync_reject_hint), "R%u %s",
                 s_season.races[s_state.selected_race].round, text);
    } else {
        snprintf(s_sync_reject_hint, sizeof(s_sync_reject_hint), "POINTS %s", text);
    }
    s_sync_reject_page = s_state.page;
    s_sync_reject_until = lv_tick_get() + 3000U;
    update_manual_hint();
}

void pdkpass_ui_network_update(const pdkpass_network_update_t *update)
{
    if (!update) return;
    pdkpass_network_state_t previous_state = s_network_state;
    bool was_hotspot = s_hotspot_active;
    s_hotspot_active = update->hotspot_active;
    s_setup_seconds_left = update->setup_seconds_left;
    s_network_state = update->state;
    s_time_valid = update->time_valid;
    s_time_estimated = update->time_estimated;
    bool error_changed = strcmp(s_setup_error, update->setup_error ? update->setup_error : "") != 0;
    bool credentials_changed =
        strcmp(s_setup_ssid, update->setup_ssid ? update->setup_ssid : "") != 0 ||
        strcmp(s_setup_password, update->setup_password ? update->setup_password : "") != 0;
    snprintf(s_setup_error, sizeof(s_setup_error), "%s",
             update->setup_error ? update->setup_error : "");
    snprintf(s_setup_ssid, sizeof(s_setup_ssid), "%s",
             update->setup_ssid ? update->setup_ssid : "");
    snprintf(s_setup_password, sizeof(s_setup_password), "%s",
             update->setup_password ? update->setup_password : "");
    bool new_setup = s_hotspot_active && (!was_hotspot || credentials_changed);
    if (!s_hotspot_active || new_setup) {
        s_setup_show_info = false;
        s_setup_qr_failed = false;
    } else if (credentials_changed) {
        s_setup_qr_failed = false;
    }
    // AP readiness owns the provisioning page, even if coalesced status updates
    // arrive after the user has navigated away from the progress screen.
    if (new_setup)
        s_state.page = PDKPASS_PAGE_NETWORK_PROGRESS;
    if (s_hotspot_active && s_setup_error[0]) s_setup_show_info = true;
    if (s_state.page == PDKPASS_PAGE_NETWORK_PROGRESS && !s_hotspot_active &&
        (update->state == PDKPASS_NETWORK_ONLINE || update->state == PDKPASS_NETWORK_SYNCING ||
         (was_hotspot && !s_hotspot_active))) s_state.page = PDKPASS_PAGE_HOME;
    if (s_setup_countdown && !error_changed)
        lv_label_set_text_fmt(s_setup_countdown, "AUTO OFF %02u:%02u",
                             s_setup_seconds_left / 60U, s_setup_seconds_left % 60U);
    update_network_label();
    clock_tick(NULL);
    if (previous_state != s_network_state || error_changed ||
        was_hotspot != s_hotspot_active || credentials_changed) render();
}

void pdkpass_ui_results_update(size_t race_index)
{
    if ((s_state.page == PDKPASS_PAGE_HOME ||
         s_state.page == PDKPASS_PAGE_RESULTS ||
         s_state.page == PDKPASS_PAGE_RACE_DETAIL) &&
        s_state.selected_race == race_index) render();
}

void pdkpass_ui_sync_status_update(void)
{
    if (s_state.page == PDKPASS_PAGE_NETWORK) render();
}

bool pdkpass_ui_season_update(void)
{
    // Already serialized by LVGL: copy directly into persistent UI storage.
    if (!pdkpass_season_snapshot(&s_season)) return false;
    if (!pdkpass_season_team_snapshot(&s_team_standings)) return false;
    if (s_state.selected_team >= s_team_standings.count)
        s_state.selected_team = s_team_standings.count ? s_team_standings.count - 1U : 0U;
    s_list_page = -1;
    if (s_state.selected_race >= s_season.race_count) {
        s_state.selected_race = s_season.race_count > 0U
                                    ? s_season.race_count - 1U
                                    : 0U;
    }
    if (s_state.selected_driver >= s_season.driver_count) {
        s_state.selected_driver = s_season.driver_count > 0U
                                      ? s_season.driver_count - 1U
                                      : 0U;
    }
    if (s_time_valid) {
        int64_t now = (int64_t)time(NULL);
        size_t next = pdkpass_schedule_next_race(now, s_season.races,
                                                 s_season.race_count);
        pdkpass_state_set_home_race(&s_state, next, s_season.race_count);
    }
    render();
    return true;
}

void pdkpass_ui_key(bsp_btn_t btn, bsp_btn_ev_t ev)
{
    if (s_reminder_visible) { pdkpass_ui_reminder_dismiss(); return; }
    bool was_off = s_idle_stage == 2;
    if (ev == BSP_BTN_CLICK || ev == BSP_BTN_LONG) {
        pdkpass_power_display(true);
        if (was_off) {
            if (bsp_display_sleep(false) != ESP_OK) {
                pdkpass_power_display(false);
                return; // Keep dark and retry on the next key.
            }
            bsp_lvgl_set_drawing(true);
        }
        s_last_activity = lv_tick_get();
        s_idle_stage = 0;
        update_key_sound_context();
        if (was_off) {
            manual_sync_tick(NULL);
            lv_timer_reset(s_sync_timer);
            lv_timer_resume(s_sync_timer);
        }
        lv_timer_set_period(s_idle_timer, IDLE_DIM_SECONDS * 1000U);
        lv_timer_reset(s_idle_timer);
        lv_timer_resume(s_idle_timer);
        bsp_display_backlight(100);
    }
    if (was_off) {
        if (s_needs_render) render();
        if (s_state.page == PDKPASS_PAGE_RESULTS ||
            s_state.page == PDKPASS_PAGE_RACE_DETAIL)
            pdkpass_results_request_race(s_state.selected_race);
        return;
    }

    pdkpass_input_t input;
    if (btn == BSP_BTN_OK && ev == BSP_BTN_LONG) {
        input = PDKPASS_INPUT_BACK;
    } else if (s_state.page == PDKPASS_PAGE_HOME &&
               btn == BSP_BTN_UP && ev == BSP_BTN_LONG) {
        input = PDKPASS_INPUT_UP_LONG;
    } else if (s_state.page == PDKPASS_PAGE_HOME &&
               btn == BSP_BTN_DOWN && ev == BSP_BTN_LONG) {
        input = PDKPASS_INPUT_DOWN_LONG;
    } else if (ev != BSP_BTN_CLICK) {
        return;
    } else if (btn == BSP_BTN_UP) {
        input = PDKPASS_INPUT_UP;
    } else if (btn == BSP_BTN_DOWN) {
        input = PDKPASS_INPUT_DOWN;
    } else {
        input = PDKPASS_INPUT_OK;
    }

    pdkpass_state_t previous = s_state;
    if (s_hotspot_active &&
        (s_state.page == PDKPASS_PAGE_HOME ||
         s_state.page == PDKPASS_PAGE_NETWORK_PROGRESS)) {
        if (input == PDKPASS_INPUT_OK && !s_setup_qr_failed) {
            s_setup_show_info = !s_setup_show_info;
            render();
        } else if (input == PDKPASS_INPUT_BACK) {
            pdkpass_network_request(PDKPASS_NETWORK_CANCEL);
            s_setup_show_info = false;
            s_state.page = PDKPASS_PAGE_NETWORK;
            render();
        }
        return;
    }
    if (s_state.page == PDKPASS_PAGE_NETWORK_PROGRESS) {
        if (input == PDKPASS_INPUT_BACK ||
            (input == PDKPASS_INPUT_OK && !s_hotspot_active &&
             s_network_state != PDKPASS_NETWORK_CONNECTING)) {
            pdkpass_network_request(PDKPASS_NETWORK_CANCEL);
            s_state.page = PDKPASS_PAGE_NETWORK;
            render();
        }
        return;
    }
    if (s_state.page == PDKPASS_PAGE_NETWORK && input == PDKPASS_INPUT_OK &&
        s_state.network_selection == 3U) {
        pdkpass_sound_set_beep_enabled(!pdkpass_sound_beep_enabled());
        render();
        return;
    }
    if (s_state.page == PDKPASS_PAGE_NETWORK && input == PDKPASS_INPUT_OK &&
        s_state.network_selection == 2U) {
        pdkpass_reminder_set_enabled(!pdkpass_reminder_enabled());
        render();
        return;
    }
    if (input == PDKPASS_INPUT_OK &&
        (s_state.page == PDKPASS_PAGE_RESULTS ||
         s_state.page == PDKPASS_PAGE_STANDINGS ||
         s_state.page == PDKPASS_PAGE_TEAM_STANDINGS)) {
        pdkpass_manual_state_t state = s_state.page == PDKPASS_PAGE_RESULTS
            ? pdkpass_results_force_session(s_state.selected_race, s_state.selected_session)
            : pdkpass_season_force_points(
                s_state.page == PDKPASS_PAGE_TEAM_STANDINGS
                    ? PDKPASS_POINTS_TEAMS : PDKPASS_POINTS_DRIVERS);
        if (state == PDKPASS_MANUAL_RUNNING) {
            s_sync_reject_until = 0U;
            s_sync_cooldown_until_us = 0;
            update_manual_hint();
        } else show_manual_sync_rejection(state);
        return;
    }
    if ((s_state.page == PDKPASS_PAGE_NETWORK && input == PDKPASS_INPUT_OK &&
         s_state.network_selection < 2U) ||
        (s_state.page == PDKPASS_PAGE_NETWORK_CONFIRM && input == PDKPASS_INPUT_OK)) {
        bool setup = s_state.network_selection == 0U;
        bool connected = s_network_state == PDKPASS_NETWORK_ONLINE ||
                         s_network_state == PDKPASS_NETWORK_SYNCING ||
                         s_network_state == PDKPASS_NETWORK_TIME_ERROR;
        if (!setup && connected) { s_state.page = PDKPASS_PAGE_HOME; render(); return; }
        if (setup && connected && s_state.page != PDKPASS_PAGE_NETWORK_CONFIRM) {
            s_state.page = PDKPASS_PAGE_NETWORK_CONFIRM;
            render(); return;
        }
        s_state.page = PDKPASS_PAGE_NETWORK_PROGRESS;
        s_network_state = PDKPASS_NETWORK_CONNECTING;
        s_setup_error[0] = '\0';
        s_setup_show_info = false;
        s_setup_qr_failed = false;
        render();
        if (pdkpass_network_request(setup ? PDKPASS_NETWORK_OPEN_SETUP : PDKPASS_NETWORK_RETRY) != ESP_OK) {
            s_network_state = PDKPASS_NETWORK_OFFLINE;
            snprintf(s_setup_error, sizeof(s_setup_error), "START FAILED / RETRY");
            render();
        }
        return;
    }
    if (s_state.page == PDKPASS_PAGE_RESULTS) {
        uint32_t mask;
        if (read_round_sessions(s_state.selected_race, NULL, &mask))
            pdkpass_state_set_sessions(&s_state, mask);
    }
    pdkpass_state_handle(&s_state, input,
                         s_season.race_count, s_season.driver_count, s_team_standings.count);
    if (s_state.page == PDKPASS_PAGE_RACE_DETAIL &&
        (previous.page == PDKPASS_PAGE_HOME || previous.page == PDKPASS_PAGE_CALENDAR))
        s_detail_default_pending = true;
    if (memcmp(&previous, &s_state, sizeof(s_state)) == 0) return;
    update_key_sound_context();
    if (previous.page == PDKPASS_PAGE_NETWORK &&
        s_state.page == PDKPASS_PAGE_NETWORK &&
        update_network_selection(previous.network_selection,
                                 s_state.network_selection)) return;
    render();
    if (s_state.page == PDKPASS_PAGE_RESULTS ||
        (s_state.page == PDKPASS_PAGE_RACE_DETAIL &&
         previous.page != PDKPASS_PAGE_RACE_DETAIL)) {
        pdkpass_results_request_race(s_state.selected_race);
    }
}
