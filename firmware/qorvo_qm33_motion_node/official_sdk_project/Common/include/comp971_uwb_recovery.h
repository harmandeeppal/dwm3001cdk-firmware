/*
 * Pure C11 FiRa Controlee recovery state machine and callback progress tracker.
 *
 * Intentionally hardware-independent (no Nordic, Qorvo, or FreeRTOS headers)
 * so the state machine compiles and runs under host gcc with ASan/UBSan.
 * Owned exclusively by uwb_task; ranging callbacks update progress via
 * comp971_uwb_recovery_on_ranging_cb().
 */
#ifndef COMP971_UWB_RECOVERY_H
#define COMP971_UWB_RECOVERY_H

#include <stdbool.h>
#include <stdint.h>

#define COMP971_REC_BASE_TIMEOUT_MS       5000U
#define COMP971_REC_COOLDOWN_MS           5000U
#define COMP971_REC_BACKOFF_MS            2000U
#define COMP971_REC_HOLD_MS               30000U
#define COMP971_REC_MAX_ATTEMPTS          3U
#define COMP971_REC_REQUIRED_VALID_ROUNDS 2U
#define COMP971_REC_INITIAL_COOKIE        100U

enum comp971_rec_state
{
    COMP971_REC_IDLE = 0,
    COMP971_REC_COOLDOWN,
    COMP971_REC_BACKOFF,
    COMP971_REC_HOLD
};

enum comp971_rec_action
{
    COMP971_REC_ACTION_NONE = 0,
    COMP971_REC_ACTION_STAGE2_RESTART,
    COMP971_REC_ACTION_ENTER_HOLD
};

struct comp971_uwb_cb_progress
{
    uint32_t cb_sequence;
    uint32_t valid_sequence;
    uint32_t cb_valid_streak;
    uint32_t last_cb_cookie;
    uint32_t last_valid_cookie;
};

struct comp971_uwb_recovery_ctx
{
    enum comp971_rec_state state;
    uint32_t timer_start_ms;
    uint32_t start_seq;
    uint32_t session_cookie;
    uint32_t last_consumed_valid_seq;
    uint8_t attempts;
    uint8_t consecutive_valid;
};

void comp971_uwb_recovery_init(struct comp971_uwb_recovery_ctx *ctx,
                               struct comp971_uwb_cb_progress *progress);

void comp971_uwb_recovery_on_session_started(struct comp971_uwb_recovery_ctx *ctx,
                                             const struct comp971_uwb_cb_progress *progress);

void comp971_uwb_recovery_on_ranging_cb(struct comp971_uwb_cb_progress *progress,
                                        uint32_t session_cookie, bool round_valid);

enum comp971_rec_action comp971_uwb_recovery_step(
    struct comp971_uwb_recovery_ctx *ctx, const struct comp971_uwb_cb_progress *progress,
    bool session_active, uint32_t now_ms, uint32_t last_cb_ms, uint16_t restart_jitter_ms);

enum comp971_rec_action comp971_uwb_recovery_on_restart_result(
    struct comp971_uwb_recovery_ctx *ctx, const struct comp971_uwb_cb_progress *progress,
    uint32_t now_ms, bool restart_ok);

#endif /* COMP971_UWB_RECOVERY_H */
