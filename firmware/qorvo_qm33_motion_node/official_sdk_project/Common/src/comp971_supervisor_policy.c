/*
 * Pure C11 Pelvis supervisor soft-recovery escalation policy (D-04).
 */
#include "comp971_supervisor_policy.h"

#include <stddef.h>

void comp971_supervisor_policy_init(struct comp971_supervisor_policy_ctx *ctx)
{
    if (ctx == NULL)
    {
        return;
    }

    ctx->state = COMP971_SUP_NORMAL;
    ctx->stall_active = false;
    ctx->stall_start_ms = 0U;
    ctx->window_initialized = false;
    ctx->window_start_ms = 0U;
    ctx->window_start_block = 0U;
    ctx->soft_req_ms = 0U;
    ctx->soft_req_cb_seq = 0U;
    ctx->soft_req_block = 0U;
    ctx->pending_trigger_flags = 0U;
    ctx->soft_recovery_requests = 0U;
    ctx->soft_recovery_success_count = 0U;
}

bool comp971_supervisor_eval_reset_guard(uint32_t now_uptime_ms,
                                         uint32_t *last_reset_ms,
                                         uint8_t *reset_loop_count)
{
    if ((last_reset_ms == NULL) || (reset_loop_count == NULL))
    {
        return false;
    }

    if ((*last_reset_ms != 0U) &&
        ((uint32_t)(now_uptime_ms - *last_reset_ms) < COMP971_SUP_RESET_LOOP_WINDOW_MS))
    {
        if (*reset_loop_count < UINT8_MAX)
        {
            (*reset_loop_count)++;
        }
    }
    else
    {
        *reset_loop_count = 1U;
    }

    *last_reset_ms = now_uptime_ms;
    return (*reset_loop_count <= COMP971_SUP_RESET_LOOP_MAX);
}

enum comp971_sup_action comp971_supervisor_policy_step(
    struct comp971_supervisor_policy_ctx *ctx, bool uwb_started,
    uint32_t now_ms, uint32_t last_cb_ms, uint32_t cb_seq, uint32_t cur_block,
    uint32_t *last_reset_ms, uint8_t *reset_loop_count,
    uint32_t *out_stall_ms, uint16_t *out_trigger_flags)
{
    if (out_stall_ms != NULL)
    {
        *out_stall_ms = 0U;
    }
    if (out_trigger_flags != NULL)
    {
        *out_trigger_flags = 0U;
    }

    if ((ctx == NULL) || !uwb_started)
    {
        return COMP971_SUP_ACTION_FEED_WDT;
    }

    const uint32_t cb_delta_ms = (uint32_t)(now_ms - last_cb_ms);

    if (ctx->state == COMP971_SUP_SOFT_RECOVERY_PENDING)
    {
        const bool cb_resumed = (cb_seq != ctx->soft_req_cb_seq) &&
                                (cb_delta_ms < COMP971_SUP_STALL_THRESHOLD_MS) &&
                                ((cur_block > ctx->soft_req_block) ||
                                 (cur_block < COMP971_SUP_MIN_STEADY_BLOCK));
        if (cb_resumed)
        {
            ctx->state = COMP971_SUP_NORMAL;
            ctx->stall_active = false;
            ctx->window_initialized = true;
            ctx->window_start_ms = now_ms;
            ctx->window_start_block = cur_block;
            ctx->pending_trigger_flags = 0U;
            ctx->soft_recovery_success_count++;
            return COMP971_SUP_ACTION_FEED_WDT;
        }

        const uint32_t soft_wait_ms = (uint32_t)(now_ms - ctx->soft_req_ms);
        if (soft_wait_ms >= COMP971_SUP_SOFT_GRACE_MS)
        {
            const uint32_t total_stall_ms = (uint32_t)(now_ms - ctx->stall_start_ms);
            if (out_stall_ms != NULL)
            {
                *out_stall_ms = total_stall_ms;
            }
            if (out_trigger_flags != NULL)
            {
                *out_trigger_flags = ctx->pending_trigger_flags;
            }

            if (comp971_supervisor_eval_reset_guard(now_ms, last_reset_ms, reset_loop_count))
            {
                return COMP971_SUP_ACTION_HARD_RESET;
            }
            return COMP971_SUP_ACTION_LOOP_GUARD_HOLD;
        }

        return COMP971_SUP_ACTION_FEED_WDT;
    }

    if (!ctx->window_initialized)
    {
        ctx->window_initialized = true;
        ctx->window_start_ms = now_ms;
        ctx->window_start_block = cur_block;
    }

    const uint32_t win_delta_ms = (uint32_t)(now_ms - ctx->window_start_ms);
    bool block_progress_stalled = false;
    if (win_delta_ms >= COMP971_SUP_STALL_THRESHOLD_MS)
    {
        const uint32_t block_delta = (uint32_t)(cur_block - ctx->window_start_block);
        if ((cur_block >= COMP971_SUP_MIN_STEADY_BLOCK) &&
            (block_delta < COMP971_SUP_MIN_BLOCKS_PER_WIN))
        {
            block_progress_stalled = true;
        }
        else
        {
            ctx->window_start_ms = now_ms;
            ctx->window_start_block = cur_block;
        }
    }

    const bool cb_age_stalled = (cb_delta_ms >= COMP971_SUP_STALL_THRESHOLD_MS);
    if (!cb_age_stalled && !block_progress_stalled)
    {
        ctx->stall_active = false;
        return COMP971_SUP_ACTION_FEED_WDT;
    }

    if (!ctx->stall_active)
    {
        ctx->stall_active = true;
        ctx->stall_start_ms = now_ms;
    }

    const uint32_t stall_ms = (uint32_t)(now_ms - ctx->stall_start_ms);
    if (stall_ms >= COMP971_SUP_STALL_THRESHOLD_MS)
    {
        uint16_t trig_flags = 0U;
        if (cb_age_stalled)
        {
            trig_flags |= COMP971_SUP_TRIG_CALLBACK_AGE;
        }
        if (block_progress_stalled)
        {
            trig_flags |= COMP971_SUP_TRIG_BLOCK_PROGRESS;
        }

        ctx->state = COMP971_SUP_SOFT_RECOVERY_PENDING;
        ctx->soft_req_ms = now_ms;
        ctx->soft_req_cb_seq = cb_seq;
        ctx->soft_req_block = cur_block;
        ctx->pending_trigger_flags = trig_flags;
        ctx->soft_recovery_requests++;

        if (out_stall_ms != NULL)
        {
            *out_stall_ms = stall_ms;
        }
        if (out_trigger_flags != NULL)
        {
            *out_trigger_flags = trig_flags;
        }
        return COMP971_SUP_ACTION_REQUEST_SOFT_RESTART;
    }

    return COMP971_SUP_ACTION_FEED_WDT;
}
