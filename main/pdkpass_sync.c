#include "pdkpass_sync_policy.h"
#include "pdkpass_network.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"
#include "freertos/task.h"
#include "nvs.h"
#include <limits.h>

#define SYNC_WORKER_PRIORITY 3U
#define SYNC_WAKE_BIT(svc)   (1U << (unsigned)(svc))
#define SYNC_RECALC_BIT      (1U << (unsigned)PDKPASS_SYNC_COUNT)
#define SYNC_ALL_BITS        (SYNC_WAKE_BIT(PDKPASS_SYNC_SEASON) | \
                              SYNC_WAKE_BIT(PDKPASS_SYNC_RESULTS) | \
                              SYNC_RECALC_BIT)

static portMUX_TYPE s_guard = portMUX_INITIALIZER_UNLOCKED;
static pdkpass_sync_policy_t s_policy;
static int64_t s_last_success[PDKPASS_SYNC_STATUS_COUNT];
static void (*s_status_callback)(void);
// 共享后台同步 Worker 状态：合并 season 与 results 两个串行 HTTP 服务到同一常驻任务。
static EventGroupHandle_t s_worker_events;
static TaskHandle_t s_worker_task;
static pdkpass_sync_step_fn s_worker_steps[PDKPASS_SYNC_COUNT];
static int64_t s_worker_due_us[PDKPASS_SYNC_COUNT];
static const char *const s_status_keys[PDKPASS_SYNC_STATUS_COUNT] = {
    "calendar", "results", "drivers", "teams",
};

void pdkpass_sync_status_init(void (*callback)(void))
{
    s_status_callback = callback;
    nvs_handle_t handle;
    if (nvs_open("pdk_sync", NVS_READONLY, &handle) != ESP_OK) return;
    for (unsigned i = 0; i < PDKPASS_SYNC_STATUS_COUNT; i++) {
        int64_t saved = 0;
        if (nvs_get_i64(handle, s_status_keys[i], &saved) == ESP_OK &&
            saved >= 1767225600LL && saved <= 4102444800LL) {
            s_last_success[i] = saved;
        }
    }
    nvs_close(handle);
}

int64_t pdkpass_sync_last_success(pdkpass_sync_status_t service)
{
    if ((unsigned)service >= PDKPASS_SYNC_STATUS_COUNT) return 0;
    portENTER_CRITICAL(&s_guard);
    int64_t last = s_last_success[service];
    portEXIT_CRITICAL(&s_guard);
    return last;
}

void pdkpass_sync_mark_success(pdkpass_sync_status_t service, int64_t utc)
{
    if ((unsigned)service >= PDKPASS_SYNC_STATUS_COUNT ||
        utc < 1767225600LL || utc > 4102444800LL) return;
    int64_t previous = pdkpass_sync_last_success(service);
    if (previous > 0 && (previous + 28800LL) / 86400LL ==
                        (utc + 28800LL) / 86400LL) return;

    nvs_handle_t handle;
    if (nvs_open("pdk_sync", NVS_READWRITE, &handle) != ESP_OK) return;
    esp_err_t err = nvs_set_i64(handle, s_status_keys[service], utc);
    if (err == ESP_OK) err = nvs_commit(handle);
    nvs_close(handle);
    if (err != ESP_OK) return;
    portENTER_CRITICAL(&s_guard);
    s_last_success[service] = utc;
    portEXIT_CRITICAL(&s_guard);
    if (s_status_callback) s_status_callback();
}

void pdkpass_sync_plan(pdkpass_sync_service_t service, uint32_t delay_ms)
{
    if ((unsigned)service >= PDKPASS_SYNC_COUNT) return;
    int64_t due = esp_timer_get_time() / 1000 + delay_ms;
    portENTER_CRITICAL(&s_guard);
    s_policy.due_ms[service] = due;
    portEXIT_CRITICAL(&s_guard);
    pdkpass_network_request(PDKPASS_NETWORK_POLICY);
}

uint32_t pdkpass_sync_wait_ms(pdkpass_sync_service_t service)
{
    int64_t now = esp_timer_get_time() / 1000;
    portENTER_CRITICAL(&s_guard);
    uint32_t wait = pdkpass_sync_policy_wait(&s_policy, service, now);
    portEXIT_CRITICAL(&s_guard);
    return wait;
}

void pdkpass_sync_hold(pdkpass_sync_service_t service, bool held)
{
    if ((unsigned)service >= PDKPASS_SYNC_COUNT) return;
    portENTER_CRITICAL(&s_guard);
    s_policy.held[service] = held;
    portEXIT_CRITICAL(&s_guard);
    pdkpass_network_request(PDKPASS_NETWORK_POLICY);
}

bool pdkpass_sync_idle(void)
{
    int64_t now = esp_timer_get_time() / 1000;
    portENTER_CRITICAL(&s_guard);
    bool idle = pdkpass_sync_policy_idle(&s_policy, now);
    portEXIT_CRITICAL(&s_guard);
    return idle;
}

// 计算所有已注册同步服务中最早到期的剩余 FreeRTOS tick 数；全部为 INT64_MAX 时返回 portMAX_DELAY。
static TickType_t next_worker_wait_ticks(void)
{
    int64_t now_us = esp_timer_get_time();
    int64_t earliest_us = INT64_MAX;
    portENTER_CRITICAL(&s_guard);
    for (unsigned i = 0; i < PDKPASS_SYNC_COUNT; i++) {
        if (s_worker_steps[i] && s_worker_due_us[i] < earliest_us) {
            earliest_us = s_worker_due_us[i];
        }
    }
    portEXIT_CRITICAL(&s_guard);
    if (earliest_us == INT64_MAX) return portMAX_DELAY;
    if (earliest_us <= now_us) return 0;
    int64_t remaining_ms = (earliest_us - now_us + 999LL) / 1000LL;
    if (remaining_ms > (int64_t)(UINT32_MAX / 2U)) {
        remaining_ms = (int64_t)(UINT32_MAX / 2U);
    }
    TickType_t ticks = pdMS_TO_TICKS((uint32_t)remaining_ms);
    return ticks ? ticks : 1;
}

// 共享同步 Worker 主循环：按事件位或单调时钟到期顺序依次驱动 season 与 results 单步状态机。
// 在 step() 执行期间新到达的唤醒位保留在 s_worker_events 中，下一轮 WaitBits 立即零延迟消费。
static void sync_worker_task(void *arg)
{
    (void)arg;
    for (;;) {
        TickType_t wait_ticks = next_worker_wait_ticks();
        EventBits_t bits = xEventGroupWaitBits(s_worker_events, SYNC_ALL_BITS,
                                               pdTRUE, pdFALSE, wait_ticks);
        for (unsigned i = 0; i < PDKPASS_SYNC_COUNT; i++) {
            pdkpass_sync_step_fn step = NULL;
            int64_t due_us = INT64_MAX;
            portENTER_CRITICAL(&s_guard);
            step = s_worker_steps[i];
            due_us = s_worker_due_us[i];
            portEXIT_CRITICAL(&s_guard);
            if (!step) continue;
            bool woken = (bits & SYNC_WAKE_BIT(i)) != 0U;
            if (!woken && esp_timer_get_time() < due_us) continue;
            uint32_t delay_ms = step();
            int64_t next_due = delay_ms == UINT32_MAX
                ? INT64_MAX
                : esp_timer_get_time() + (int64_t)delay_ms * 1000LL;
            portENTER_CRITICAL(&s_guard);
            s_worker_due_us[i] = next_due;
            portEXIT_CRITICAL(&s_guard);
        }
    }
}

bool pdkpass_sync_worker_register(pdkpass_sync_service_t service,
                                  pdkpass_sync_step_fn step,
                                  uint32_t initial_delay_ms)
{
    if ((unsigned)service >= PDKPASS_SYNC_COUNT || !step) return false;
    portENTER_CRITICAL(&s_guard);
    bool already = s_worker_steps[service] != NULL;
    portEXIT_CRITICAL(&s_guard);
    if (already) return false;

    bool created_events = false;
    if (!s_worker_events) {
        s_worker_events = xEventGroupCreate();
        if (!s_worker_events) return false;
        created_events = true;
    }
    int64_t initial_due = initial_delay_ms == UINT32_MAX
        ? INT64_MAX
        : esp_timer_get_time() + (int64_t)initial_delay_ms * 1000LL;
    portENTER_CRITICAL(&s_guard);
    s_worker_steps[service] = step;
    s_worker_due_us[service] = initial_due;
    portEXIT_CRITICAL(&s_guard);

    if (!s_worker_task) {
        if (xTaskCreate(sync_worker_task, "pdk_sync",
                        PDKPASS_SYNC_WORKER_STACK_BYTES, NULL,
                        SYNC_WORKER_PRIORITY, &s_worker_task) != pdPASS) {
            s_worker_task = NULL;
            portENTER_CRITICAL(&s_guard);
            s_worker_steps[service] = NULL;
            s_worker_due_us[service] = INT64_MAX;
            portEXIT_CRITICAL(&s_guard);
            if (created_events) {
                vEventGroupDelete(s_worker_events);
                s_worker_events = NULL;
            }
            return false;
        }
    } else {
        xEventGroupSetBits(s_worker_events, SYNC_RECALC_BIT);
    }
    return true;
}

void pdkpass_sync_worker_wake(pdkpass_sync_service_t service)
{
    if ((unsigned)service >= PDKPASS_SYNC_COUNT || !s_worker_events) return;
    xEventGroupSetBits(s_worker_events, SYNC_WAKE_BIT(service));
}
