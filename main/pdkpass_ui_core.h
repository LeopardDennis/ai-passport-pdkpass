#pragma once

// PDKPASS 纯逻辑 UI 计算与文本格式化核心模块。
// 与 LVGL、FreeRTOS 和 ESP-IDF 外设完全解耦，可在主机测试与固件中直接共享链接。

#include "pdkpass_data.h"
#include "pdkpass_results_core.h"
#include "pdkpass_sync_policy.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// 北京时间（UTC+8）相对 UTC 的固定秒数偏移。
#define PDKPASS_BEIJING_OFFSET_SECONDS 28800LL

// 按 BT.601 感知亮度阈值（150.0 / 255）为实心色块选择深色墨水（UI_INK）或纯白前景。
// 参数 color 为 24 位 0xRRGGBB；纯函数，任意任务上下文可安全调用。
uint32_t pdkpass_ui_contrast_color(uint32_t color);

// 计算 24 位 sRGB 颜色的线性相对亮度，返回值归一化到 0..65535。
uint32_t pdkpass_ui_color_luminance(uint32_t color);

// 判断背景色与前景色是否满足 WCAG AA 正文对比度（>= 4.5:1）。
bool pdkpass_ui_has_text_contrast(uint32_t background, uint32_t foreground);

// 为给定背景色挑选可读文本颜色：优先纸白（UI_PAPER）或墨黑（UI_INK），兜底纯白/纯黑。
uint32_t pdkpass_ui_readable_text_color(uint32_t background);

// 按百分比权重（other_weight 取 0..100）在 RGB 空间线性混合两种颜色。
uint32_t pdkpass_ui_color_mix(uint32_t color, uint32_t other, unsigned other_weight);

// 解析领奖台车手卡片的主题强调色：优先结果内置色，其次匹配积分榜车手代码或车队名，最后回退分站色。
uint32_t pdkpass_ui_result_driver_accent(const pdkpass_podium_driver_t *result,
                                         const pdkpass_driver_t *drivers,
                                         size_t driver_count,
                                         uint32_t fallback);

// 格式化领奖台车手显示全名：若积分榜存在同代码同姓氏的已知名字则拼接 "FIRST LAST"，否则仅输出姓氏或三字码。
void pdkpass_ui_podium_display_name(const pdkpass_podium_driver_t *result,
                                    const pdkpass_driver_t *drivers,
                                    size_t driver_count,
                                    char *out, size_t capacity);

// 将超长赛道名称映射为适合 240px 屏幕宽度展示的紧凑短名（如 SPA-FRANCORCHAMPS -> SPA）。
const char *pdkpass_ui_circuit_display_name(const char *circuit);

// 返回分节类型的最多 5 字符紧凑短标签（如 "FP1"、"SPR Q"、"QUALI"），用于详情列表和底部提示。
const char *pdkpass_ui_session_short_label(pdkpass_session_kind_t session);

// 根据离线赛历第二场文本判断周末中段主分节是冲刺排位赛（SPR Q）还是常规排位赛（QUALI）。
pdkpass_session_kind_t pdkpass_ui_detail_middle_session(const pdkpass_race_t *race);

// 解析内置离线赛历行（如 "FP1   06 MAR 09:30"）对应的北京时间开赛时刻，返回 UTC 秒；格式不合法时返回 0。
int64_t pdkpass_ui_calendar_session_start(unsigned year, const char *line);

// 格式化网络菜单顶部的数据同步状态行，区分当前赛季日期、跨赛季未同步、无日期旧缓存和从未同步。
void pdkpass_ui_format_sync_line(pdkpass_sync_status_t service,
                                 unsigned season_year,
                                 int64_t last_utc,
                                 bool cached,
                                 char *line,
                                 size_t size);
