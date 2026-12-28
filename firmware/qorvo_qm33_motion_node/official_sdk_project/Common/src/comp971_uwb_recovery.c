#include "comp971_uwb_recovery.h"

#include <stddef.h>

void comp971_uwb_recovery_init(struct comp971_uwb_recovery_ctx *ctx,
                               struct comp971_uwb_cb_progress *progress)
{
    if (ctx != NULL)
    {
        ctx->state = COMP971_REC_IDLE;
        ctx->timer_start_ms = 0U;
        ctx->start_seq = 0U;
        ctx->session_cookie = COMP971_REC_INITIAL_COOKIE;
        ctx->last_consumed_valid_seq = 0U;
        ctx->attempts = 0U;
        ctx->consecutive_valid = 0U;
    }

    if (progress != NULL)
    {
        progress->cb_sequence = 0U;
        progress->valid_sequence = 0U;
        progress->cb_valid_streak = 0U;
        progress->last_cb_cookie = 0U;
        progress->last_valid_cookie = 0U;
    }
}

void comp971_uwb_recovery_on_session_started(struct comp971_uwb_recovery_ctx *ctx,
                                             const struct comp971_uwb_cb_progress *progress)
{
    if ((ctx == NULL) || (progress == NULL))
    {
        return;
    }

    ctx->session_cookie++;
    ctx->state = COMP971_REC_IDLE;
    ctx->timer_start_ms = 0U;
    ctx->start_seq = progress->cb_sequence;
    ctx->last_consumed_valid_seq = progress->valid_sequence;
    ctx->attempts = 0U;
    ctx->consecutive_valid = 0U;
}

void comp971_uwb_recovery_on_ranging_cb(struct comp971_uwb_cb_progress *progress,
                                        uint32_t session_cookie, bool round_valid)
{
    if (progress == NULL)
    {
        return;
    }

    /* Update callback counters for both Controller and Controlee roles (D-01 fix). */
    progress->cb_sequence++;
    progress->last_cb_cookie = session_cookie;

    if (round_valid)
    {
        progress->valid_sequence++;
        progress->cb_valid_streak++;
        progress->last_valid_cookie = session_cookie;
    }
    else
    {
        progress->cb_valid_streak = 0U;
    }
}

enum comp971_rec_action comp971_uwb_recovery_step(
    struct comp971_uwb_recovery_ctx *ctx, const struct comp971_uwb_cb_progress *progress,
    bool session_active, uint32_t now_ms, uint32_t last_cb_ms, uint16_t restart_jitter_ms)
{
    if ((ctx == NULL) || (progress == NULL))
    {
        return COMP971_REC_ACTION_NONE;
    }

    const uint32_t cb_seq = progress->cb_sequence;
    const uint32_t val_seq = progress->valid_sequence;
    const uint32_t cb_streak = progress->cb_valid_streak;
    const uint32_t cb_cookie = progress->last_cb_cookie;
    const uint32_t val_cookie = progress->last_valid_cookie;

    switch (ctx->state)
    {
        case COMP971_REC_IDLE:
        {
            if (session_active)
            {
                const uint32_t delta_ms = (uint32_t)(now_ms - last_cb_ms);
                const uint32_t threshold_ms =
                    COMP971_REC_BASE_TIMEOUT_MS + (uint32_t)restart_jitter_ms;
                if (delta_ms >= threshold_ms)
                {
                    ctx->attempts++;
                    return COMP971_REC_ACTION_STAGE2_RESTART;
                }
            }
            return COMP971_REC_ACTION_NONE;
        }

        case COMP971_REC_COOLDOWN:
        {
            if ((cb_seq > ctx->start_seq) && (cb_cookie == ctx->session_cookie))
            {
                const uint32_t new_cb_count = cb_seq - ctx->start_seq;
                const uint32_t new_valid_count =
                    (val_seq >= ctx->last_consumed_valid_seq)
                        ? (val_seq - ctx->last_consumed_valid_seq)
                        : 0U;

                if ((cb_streak == 0U) || (new_valid_count < new_cb_count))
                {
                    /* An intervening failure occurred: restart consecutive valid count. */
                    ctx->consecutive_valid = 0U;
                    ctx->last_consumed_valid_seq = val_seq;
                }
                else if ((new_valid_count > 0U) && (val_cookie == ctx->session_cookie))
                {
                    const uint32_t sum = (uint32_t)ctx->consecutive_valid + new_valid_count;
                    ctx->consecutive_valid = (sum > 255U) ? 255U : (uint8_t)sum;
                    ctx->last_consumed_valid_seq = val_seq;
                }
                ctx->start_seq = cb_seq;

                if ((ctx->consecutive_valid >= COMP971_REC_REQUIRED_VALID_ROUNDS) &&
                    (cb_streak >= COMP971_REC_REQUIRED_VALID_ROUNDS))
                {
                    ctx->state = COMP971_REC_IDLE;
                    ctx->attempts = 0U;
                    ctx->consecutive_valid = 0U;
                    return COMP971_REC_ACTION_NONE;
                }
            }

            const uint32_t cd_ms = (uint32_t)(now_ms - ctx->timer_start_ms);
            if (cd_ms >= COMP971_REC_COOLDOWN_MS)
            {
                ctx->attempts++;
                ctx->timer_start_ms = now_ms;
                if (ctx->attempts >= COMP971_REC_MAX_ATTEMPTS)
                {
                    ctx->state = COMP971_REC_HOLD;
                    return COMP971_REC_ACTION_ENTER_HOLD;
                }
                ctx->state = COMP971_REC_BACKOFF;
            }
            return COMP971_REC_ACTION_NONE;
        }

        case COMP971_REC_BACKOFF:
        {
            const uint32_t bo_ms = (uint32_t)(now_ms - ctx->timer_start_ms);
            if (bo_ms >= COMP971_REC_BACKOFF_MS)
            {
                return COMP971_REC_ACTION_STAGE2_RESTART;
            }
            return COMP971_REC_ACTION_NONE;
        }

        case COMP971_REC_HOLD:
        {
            const uint32_t hold_ms = (uint32_t)(now_ms - ctx->timer_start_ms);
            if (hold_ms >= COMP971_REC_HOLD_MS)
            {
                ctx->attempts = 0U;
                ctx->state = COMP971_REC_IDLE;
            }
            return COMP971_REC_ACTION_NONE;
        }

        default:
            ctx->state = COMP971_REC_IDLE;
            return COMP971_REC_ACTION_NONE;
    }
}

enum comp971_rec_action comp971_uwb_recovery_on_restart_result(
    struct comp971_uwb_recovery_ctx *ctx, const struct comp971_uwb_cb_progress *progress,
    uint32_t now_ms, bool restart_ok)
{
    if ((ctx == NULL) || (progress == NULL))
    {
        return COMP971_REC_ACTION_NONE;
    }

    if (restart_ok)
    {
        ctx->session_cookie++;
        ctx->state = COMP971_REC_COOLDOWN;
        ctx->timer_start_ms = now_ms;
        ctx->start_seq = progress->cb_sequence;
        ctx->consecutive_valid = 0U;
        ctx->last_consumed_valid_seq = progress->valid_sequence;
        return COMP971_REC_ACTION_NONE;
    }

    /* IDLE already incremented attempts before invoking restart; BACKOFF counts on failure. */
    if (ctx->state == COMP971_REC_BACKOFF)
    {
        ctx->attempts++;
    }

    ctx->timer_start_ms = now_ms;
    if (ctx->attempts >= COMP971_REC_MAX_ATTEMPTS)
    {
        ctx->state = COMP971_REC_HOLD;
        return COMP971_REC_ACTION_ENTER_HOLD;
    }

    ctx->state = COMP971_REC_BACKOFF;
    return COMP971_REC_ACTION_NONE;
}
