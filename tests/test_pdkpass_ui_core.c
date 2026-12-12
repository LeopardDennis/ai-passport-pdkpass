#include "pdkpass_ui_core.h"
#include "ui_pixel_math.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

// 验证纯逻辑 UI 对比度、颜色混合、车手名拼装、离线场次时间解析与网络同步日期格式化。
int main(void)
{
    assert(pdkpass_ui_contrast_color(UI_PAPER) == UI_INK);
    assert(pdkpass_ui_contrast_color(UI_INK) == 0xFFFFFFU);
    assert(pdkpass_ui_color_luminance(0x000000U) == 0U);
    assert(pdkpass_ui_color_luminance(0xFFFFFFU) == 65535U);
    assert(pdkpass_ui_has_text_contrast(UI_INK, UI_PAPER));
    assert(!pdkpass_ui_has_text_contrast(UI_PAPER, 0xFFFFFFU));
    assert(pdkpass_ui_readable_text_color(UI_INK) == UI_PAPER);
    assert(pdkpass_ui_readable_text_color(UI_PAPER) == UI_INK);
    assert(pdkpass_ui_color_mix(0xFF0000U, 0x0000FFU, 0U) == 0xFF0000U);
    assert(pdkpass_ui_color_mix(0xFF0000U, 0x0000FFU, 100U) == 0x0000FFU);
    assert(pdkpass_ui_color_mix(0x000000U, 0xFFFFFFU, 50U) == 0x808080U);

    const pdkpass_driver_t drivers[2] = {
        {.code = "ANT", .first_name = "KIMI", .name = "ANTONELLI", .team = "MERCEDES", .accent = 0x00A19CU},
        {.code = "LEC", .first_name = "CHARLES", .name = "LECLERC", .team = "FERRARI", .accent = 0xE32636U},
    };
    pdkpass_podium_driver_t podium = {
        .position = 1, .code = "ANT", .name = "ANTONELLI", .team = "MERCEDES",
        .accent = 0x123456U, .has_accent = true,
    };
    assert(pdkpass_ui_result_driver_accent(&podium, drivers, 2, UI_RED) == 0x123456U);
    podium.has_accent = false;
    assert(pdkpass_ui_result_driver_accent(&podium, drivers, 2, UI_RED) == 0x00A19CU);
    strcpy(podium.code, "NEW");
    assert(pdkpass_ui_result_driver_accent(&podium, drivers, 2, UI_RED) == 0x00A19CU);
    strcpy(podium.team, "UNKNOWN");
    assert(pdkpass_ui_result_driver_accent(&podium, drivers, 2, UI_RED) == UI_RED);

    char full_name[32];
    strcpy(podium.code, "ANT");
    pdkpass_ui_podium_display_name(&podium, drivers, 2, full_name, sizeof(full_name));
    assert(strcmp(full_name, "KIMI ANTONELLI") == 0);
    // 同三字码但不同姓氏时不串用旧车手名字。
    strcpy(podium.name, "OTHER");
    pdkpass_ui_podium_display_name(&podium, drivers, 2, full_name, sizeof(full_name));
    assert(strcmp(full_name, "OTHER") == 0);

    assert(strcmp(pdkpass_ui_circuit_display_name("SPA-FRANCORCHAMPS"), "SPA") == 0);
    assert(strcmp(pdkpass_ui_circuit_display_name("MONZA"), "MONZA") == 0);
    assert(strcmp(pdkpass_ui_session_short_label(PDKPASS_SESSION_SPRINT_QUALIFYING), "SPR Q") == 0);
    assert(strcmp(pdkpass_ui_session_short_label(PDKPASS_SESSION_QUALIFYING), "QUALI") == 0);

    pdkpass_race_t race = {0};
    strcpy(race.session_two_cn, "SPR Q 13 MAR 15:30");
    assert(pdkpass_ui_detail_middle_session(&race) == PDKPASS_SESSION_SPRINT_QUALIFYING);
    strcpy(race.session_two_cn, "QUALI 07 MAR 13:00");
    assert(pdkpass_ui_detail_middle_session(&race) == PDKPASS_SESSION_QUALIFYING);

    // 2026-03-06 09:30+08:00 == 2026-03-06T01:30:00Z
    int64_t expected_utc = 0;
    assert(pdkpass_parse_iso8601_utc("2026-03-06T01:30:00Z", &expected_utc));
    assert(pdkpass_ui_calendar_session_start(2026, "FP1   06 MAR 09:30") == expected_utc);
    assert(pdkpass_ui_calendar_session_start(2027, "FP1   TIME TBD") == 0);

    char line[32];
    pdkpass_ui_format_sync_line(PDKPASS_SYNC_STATUS_CALENDAR, 2026, 0, false, line, sizeof(line));
    assert(strcmp(line, "CAL SYNC NEVER") == 0);
    pdkpass_ui_format_sync_line(PDKPASS_SYNC_STATUS_CALENDAR, 2026, 0, true, line, sizeof(line));
    assert(strcmp(line, "CAL CACHE DATE?") == 0);
    pdkpass_ui_format_sync_line(PDKPASS_SYNC_STATUS_CALENDAR, 2026, 1767225600LL, true, line, sizeof(line));
    assert(strcmp(line, "CAL SYNC 26.01.01") == 0);
    pdkpass_ui_format_sync_line(PDKPASS_SYNC_STATUS_RESULTS, 2027, 1798732799LL, false, line, sizeof(line));
    assert(strcmp(line, "RESULT 2027 NO SYNC") == 0);

    puts("UI core contrast, formatting and session parsing: PASS");
    return 0;
}
