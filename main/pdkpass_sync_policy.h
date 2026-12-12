#pragma once
#include <stdbool.h>
#include <stdint.h>

typedef enum { PDKPASS_SYNC_SEASON, PDKPASS_SYNC_RESULTS, PDKPASS_SYNC_COUNT } pdkpass_sync_service_t;
typedef struct {
    int64_t due_ms[PDKPASS_SYNC_COUNT];
    bool held[PDKPASS_SYNC_COUNT]; // Accepted manual work, including connection/queue waits.
} pdkpass_sync_policy_t;

uint32_t pdkpass_sync_policy_wait(const pdkpass_sync_policy_t *policy,
                                 pdkpass_sync_service_t service, int64_t now_ms);
bool pdkpass_sync_policy_idle(const pdkpass_sync_policy_t *policy, int64_t now_ms);

// Runtime scheduler. Deadlines use monotonic time, independently of SNTP jumps.
void pdkpass_sync_plan(pdkpass_sync_service_t service, uint32_t delay_ms);
uint32_t pdkpass_sync_wait_ms(pdkpass_sync_service_t service);
bool pdkpass_sync_idle(void);
// Hold from manual acceptance until terminal cleanup, independently of the
// background schedule. Call under the service lock so a new request cannot
// race the old operation's release. Never acquire the HTTP mutex from the UI.
void pdkpass_sync_hold(pdkpass_sync_service_t service, bool held);

// 共享同步任务栈预算（字节）：由 pdk_season 与 pdk_results 共用同一个常驻任务，
// 消除原先独立的 7168 字节 pdk_results 任务栈及第二套 TCB / EventGroup 开销。
#define PDKPASS_SYNC_WORKER_STACK_BYTES 9216U

// 单步同步回调：在共享 "pdk_sync" Worker 任务上下文执行一次服务迭代，
// 返回距离下次调度的等待毫秒数（UINT32_MAX 表示无限等待直至显式 wake）。
typedef uint32_t (*pdkpass_sync_step_fn)(void);

// 注册服务到共享同步 Worker；首次调用时延迟创建 EventGroup 与 "pdk_sync" 任务，
// 后续服务复用同一任务。失败时回滚未使用的同步原语并返回 false。
bool pdkpass_sync_worker_register(pdkpass_sync_service_t service,
                                  pdkpass_sync_step_fn step,
                                  uint32_t initial_delay_ms);

// 非阻塞唤醒指定服务的下一步调度（可在网络回调、UI 锁内或手动同步入口安全调用）。
void pdkpass_sync_worker_wake(pdkpass_sync_service_t service);

typedef enum {
    PDKPASS_SYNC_STATUS_CALENDAR, PDKPASS_SYNC_STATUS_RESULTS,
    PDKPASS_SYNC_STATUS_DRIVERS, PDKPASS_SYNC_STATUS_TEAMS,
    PDKPASS_SYNC_STATUS_COUNT
} pdkpass_sync_status_t;

// Persist one successful check date per data set. A day-level stamp avoids
// repeatedly writing NVS during session backfill; zero means not yet tracked.
void pdkpass_sync_status_init(void (*callback)(void));
void pdkpass_sync_mark_success(pdkpass_sync_status_t service, int64_t utc);
int64_t pdkpass_sync_last_success(pdkpass_sync_status_t service);
