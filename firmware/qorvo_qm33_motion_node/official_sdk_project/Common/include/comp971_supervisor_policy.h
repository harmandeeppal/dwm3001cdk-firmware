/*
 * Pure C11 Pelvis supervisor soft-recovery escalation policy (D-04).
 *
 * Intentionally hardware-independent (no Nordic, Qorvo, or FreeRTOS headers)
 * so the escalation state machine compiles and runs under host gcc with
 * ASan/UBSan. On a stall, requests a single-owner soft MAC restart handled by
 * uwb_task and waits a bounded grace window before escalating to hard reset.
 */
#ifndef COMP971_SUPERVISOR_POLICY_H
#define COMP971_SUPERVISOR_POLICY_H

#include <stdbool.h>
#include <stdint.h>

#define COMP971_SUP_STALL_THRESHOLD_MS    2000U
#define COMP971_SUP_SOFT_GRACE_MS         2000U
#define COMP971_SUP_MIN_BLOCKS_PER_WIN    3U
#define COMP971_SUP_MIN_STEADY_BLOCK      10U
#define COMP971_SUP_RESET_LOOP_WINDOW_MS  60000U
#define COMP971_SUP_RESET_LOOP_MAX        3U

#define COMP971_SUP_TRIG_CALLBACK_AGE     0x01U
#define COMP971_SUP_TRIG_BLOCK_PROGRESS   0x02U

enum comp971_sup_state
{
    COMP971_SUP_NORMAL = 0,
    COMP971_SUP_SOFT_RECOVERY_PENDING
};

enum comp971_sup_action
{
    COMP971_SUP_ACTION_FEED_WDT = 0,
    COMP971_SUP_ACTION_REQUEST_SOFT_RESTART,
    COMP971_SUP_ACTION_HARD_RESET,
    COMP971_SUP_ACTION_LOOP_GUARD_HOLD
};

struct comp971_supervisor_policy_ctx
{
    enum comp971_sup_state state;
    bool stall_active;
    uint32_t stall_start_ms;
    bool window_initialized;
    uint32_t window_start_ms;
    uint32_t window_start_block;
    uint32_t soft_req_ms;
    uint32_t soft_req_cb_seq;
    uint32_t soft_req_block;
    uint16_t pending_trigger_flags;
    uint32_t soft_recovery_requests;
    uint32_t soft_recovery_success_count;
};

void comp971_supervisor_policy_init(struct comp971_supervisor_policy_ctx *ctx);

/*
 * Update the retained reset-loop guard counters and return true if the hard
 * reset is allowed, or false if the loop guard limit (> 3 resets in 60 s) has
 * been exceeded and the node must hold instead of resetting.
 */
bool comp971_supervisor_eval_reset_guard(uint32_t now_uptime_ms,
                                         uint32_t *last_reset_ms,
                                         uint8_t *reset_loop_count);

enum comp971_sup_action comp971_supervisor_policy_step(
    struct comp971_supervisor_policy_ctx *ctx, bool uwb_started,
    uint32_t now_ms, uint32_t last_cb_ms, uint32_t cb_seq, uint32_t cur_block,
    uint32_t *last_reset_ms, uint8_t *reset_loop_count,
    uint32_t *out_stall_ms, uint16_t *out_trigger_flags);

#endif /* COMP971_SUPERVISOR_POLICY_H */
