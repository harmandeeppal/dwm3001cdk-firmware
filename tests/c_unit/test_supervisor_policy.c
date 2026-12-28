#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

#include "comp971_supervisor_policy.h"

static void test_normal_operation_feeds_wdt(void)
{
    struct comp971_supervisor_policy_ctx ctx;
    uint32_t last_reset_ms = 0U;
    uint8_t loop_count = 0U;
    uint32_t stall_ms = 0U;
    uint16_t trig = 0U;

    comp971_supervisor_policy_init(&ctx);

    /* Before UWB starts, always feed WDT. */
    assert(comp971_supervisor_policy_step(
               &ctx, false, 10000U, 0U, 0U, 0U,
               &last_reset_ms, &loop_count, &stall_ms, &trig) ==
           COMP971_SUP_ACTION_FEED_WDT);

    /* Healthy advancing callbacks and blocks (5 Hz -> ~10 blocks per 2 s). */
    for (uint32_t step = 0U; step < 30U; ++step)
    {
        uint32_t now_ms = 1000U + step * 200U;
        assert(comp971_supervisor_policy_step(
                   &ctx, true, now_ms, now_ms, step + 1U, step + 1U,
                   &last_reset_ms, &loop_count, &stall_ms, &trig) ==
               COMP971_SUP_ACTION_FEED_WDT);
    }
    assert(ctx.state == COMP971_SUP_NORMAL);
    assert(ctx.soft_recovery_requests == 0U);
    assert(loop_count == 0U);
}

static void test_soft_restart_requested_before_hard_reset(void)
{
    struct comp971_supervisor_policy_ctx ctx;
    uint32_t last_reset_ms = 0U;
    uint8_t loop_count = 0U;
    uint32_t stall_ms = 0U;
    uint16_t trig = 0U;

    comp971_supervisor_policy_init(&ctx);

    /* Establish steady state at t=5000 ms, block 20. */
    assert(comp971_supervisor_policy_step(
               &ctx, true, 5000U, 5000U, 20U, 20U,
               &last_reset_ms, &loop_count, &stall_ms, &trig) ==
           COMP971_SUP_ACTION_FEED_WDT);

    /* Callback freezes at 5000 ms; stall detected at 7000 ms, held until 9000 ms. */
    assert(comp971_supervisor_policy_step(
               &ctx, true, 7000U, 5000U, 20U, 20U,
               &last_reset_ms, &loop_count, &stall_ms, &trig) ==
           COMP971_SUP_ACTION_FEED_WDT);
    assert(comp971_supervisor_policy_step(
               &ctx, true, 8900U, 5000U, 20U, 20U,
               &last_reset_ms, &loop_count, &stall_ms, &trig) ==
           COMP971_SUP_ACTION_FEED_WDT);

    /* At t=9000 ms (stall_ms == 2000), request soft MAC restart first. */
    assert(comp971_supervisor_policy_step(
               &ctx, true, 9000U, 5000U, 20U, 20U,
               &last_reset_ms, &loop_count, &stall_ms, &trig) ==
           COMP971_SUP_ACTION_REQUEST_SOFT_RESTART);
    assert(ctx.state == COMP971_SUP_SOFT_RECOVERY_PENDING);
    assert(ctx.soft_recovery_requests == 1U);
    assert(stall_ms == 2000U);
    assert((trig & COMP971_SUP_TRIG_CALLBACK_AGE) != 0U);
    assert(loop_count == 0U);
}

static void test_soft_recovery_success_with_block_reset(void)
{
    struct comp971_supervisor_policy_ctx ctx;
    uint32_t last_reset_ms = 0U;
    uint8_t loop_count = 0U;
    uint32_t stall_ms = 0U;
    uint16_t trig = 0U;

    comp971_supervisor_policy_init(&ctx);

    /* Reach soft-recovery request at t=9000 ms (cb_seq=20, block=20). */
    (void)comp971_supervisor_policy_step(
        &ctx, true, 5000U, 5000U, 20U, 20U, &last_reset_ms, &loop_count, NULL, NULL);
    (void)comp971_supervisor_policy_step(
        &ctx, true, 7000U, 5000U, 20U, 20U, &last_reset_ms, &loop_count, NULL, NULL);
    assert(comp971_supervisor_policy_step(
               &ctx, true, 9000U, 5000U, 20U, 20U,
               &last_reset_ms, &loop_count, &stall_ms, &trig) ==
           COMP971_SUP_ACTION_REQUEST_SOFT_RESTART);

    /* Soft restart succeeds and restarts session at block 0 (< 10) with new cb_seq. */
    assert(comp971_supervisor_policy_step(
               &ctx, true, 9400U, 9400U, 21U, 0U,
               &last_reset_ms, &loop_count, &stall_ms, &trig) ==
           COMP971_SUP_ACTION_FEED_WDT);
    assert(ctx.state == COMP971_SUP_NORMAL);
    assert(ctx.soft_recovery_success_count == 1U);
    assert(loop_count == 0U);

    /* Also confirm recovery when block strictly increases (> soft_req_block). */
    (void)comp971_supervisor_policy_step(
        &ctx, true, 12000U, 12000U, 30U, 25U, &last_reset_ms, &loop_count, NULL, NULL);
    (void)comp971_supervisor_policy_step(
        &ctx, true, 14000U, 12000U, 30U, 25U, &last_reset_ms, &loop_count, NULL, NULL);
    assert(comp971_supervisor_policy_step(
               &ctx, true, 16000U, 12000U, 30U, 25U,
               &last_reset_ms, &loop_count, NULL, NULL) ==
           COMP971_SUP_ACTION_REQUEST_SOFT_RESTART);
    assert(comp971_supervisor_policy_step(
               &ctx, true, 16300U, 16300U, 31U, 26U,
               &last_reset_ms, &loop_count, NULL, NULL) ==
           COMP971_SUP_ACTION_FEED_WDT);
    assert(ctx.state == COMP971_SUP_NORMAL);
    assert(ctx.soft_recovery_success_count == 2U);
}

static void test_escalates_to_hard_reset_after_grace_timeout(void)
{
    struct comp971_supervisor_policy_ctx ctx;
    uint32_t last_reset_ms = 0U;
    uint8_t loop_count = 0U;
    uint32_t stall_ms = 0U;
    uint16_t trig = 0U;

    comp971_supervisor_policy_init(&ctx);

    (void)comp971_supervisor_policy_step(
        &ctx, true, 5000U, 5000U, 20U, 20U, &last_reset_ms, &loop_count, NULL, NULL);
    (void)comp971_supervisor_policy_step(
        &ctx, true, 7000U, 5000U, 20U, 20U, &last_reset_ms, &loop_count, NULL, NULL);
    assert(comp971_supervisor_policy_step(
               &ctx, true, 9000U, 5000U, 20U, 20U,
               &last_reset_ms, &loop_count, NULL, NULL) ==
           COMP971_SUP_ACTION_REQUEST_SOFT_RESTART);

    /* Wait 1900 ms with no callbacks: still feed WDT. */
    assert(comp971_supervisor_policy_step(
               &ctx, true, 10900U, 5000U, 20U, 20U,
               &last_reset_ms, &loop_count, &stall_ms, &trig) ==
           COMP971_SUP_ACTION_FEED_WDT);

    /* At t=11000 ms (2000 ms grace expired): escalate to hard reset. */
    assert(comp971_supervisor_policy_step(
               &ctx, true, 11000U, 5000U, 20U, 20U,
               &last_reset_ms, &loop_count, &stall_ms, &trig) ==
           COMP971_SUP_ACTION_HARD_RESET);
    assert(stall_ms == 4000U);
    assert((trig & COMP971_SUP_TRIG_CALLBACK_AGE) != 0U);
    assert(loop_count == 1U);
    assert(last_reset_ms == 11000U);
}

static void test_block_progress_stall_sets_flag(void)
{
    struct comp971_supervisor_policy_ctx ctx;
    uint32_t last_reset_ms = 0U;
    uint8_t loop_count = 0U;
    uint32_t stall_ms = 0U;
    uint16_t trig = 0U;

    comp971_supervisor_policy_init(&ctx);

    /* Start window at block 15. */
    assert(comp971_supervisor_policy_step(
               &ctx, true, 1000U, 1000U, 15U, 15U,
               &last_reset_ms, &loop_count, NULL, NULL) ==
           COMP971_SUP_ACTION_FEED_WDT);

    /* Callbacks remain fresh, but block index only advances by 1 (< 3) in 2000 ms. */
    assert(comp971_supervisor_policy_step(
               &ctx, true, 3000U, 2900U, 16U, 16U,
               &last_reset_ms, &loop_count, NULL, NULL) ==
           COMP971_SUP_ACTION_FEED_WDT);
    assert(comp971_supervisor_policy_step(
               &ctx, true, 5000U, 4900U, 17U, 16U,
               &last_reset_ms, &loop_count, &stall_ms, &trig) ==
           COMP971_SUP_ACTION_REQUEST_SOFT_RESTART);
    assert((trig & COMP971_SUP_TRIG_BLOCK_PROGRESS) != 0U);
    assert((trig & COMP971_SUP_TRIG_CALLBACK_AGE) == 0U);
}

static void test_reset_loop_guard_holds_and_recovers_after_60s(void)
{
    uint32_t last_reset_ms = 0U;
    uint8_t loop_count = 0U;

    /* First 3 resets within 60 s are allowed. */
    assert(comp971_supervisor_eval_reset_guard(10000U, &last_reset_ms, &loop_count));
    assert(loop_count == 1U);
    assert(comp971_supervisor_eval_reset_guard(25000U, &last_reset_ms, &loop_count));
    assert(loop_count == 2U);
    assert(comp971_supervisor_eval_reset_guard(40000U, &last_reset_ms, &loop_count));
    assert(loop_count == 3U);

    /* 4th reset within 60 s trips the guard -> hold. */
    assert(!comp971_supervisor_eval_reset_guard(55000U, &last_reset_ms, &loop_count));
    assert(loop_count == 4U);

    /* After >= 60 s quiet window, counter resets to 1 and hard reset is allowed again. */
    assert(comp971_supervisor_eval_reset_guard(115000U, &last_reset_ms, &loop_count));
    assert(loop_count == 1U);
    assert(last_reset_ms == 115000U);
}

static void test_uint32_ms_wraparound(void)
{
    struct comp971_supervisor_policy_ctx ctx;
    uint32_t last_reset_ms = 0U;
    uint8_t loop_count = 0U;
    uint32_t stall_ms = 0U;
    uint16_t trig = 0U;

    const uint32_t t0 = UINT32_MAX - 1000U;
    comp971_supervisor_policy_init(&ctx);

    assert(comp971_supervisor_policy_step(
               &ctx, true, t0, t0, 20U, 20U,
               &last_reset_ms, &loop_count, NULL, NULL) ==
           COMP971_SUP_ACTION_FEED_WDT);

    /* Cross UINT32_MAX by +2000 ms (stall begins). */
    assert(comp971_supervisor_policy_step(
               &ctx, true, t0 + 2000U, t0, 20U, 20U,
               &last_reset_ms, &loop_count, NULL, NULL) ==
           COMP971_SUP_ACTION_FEED_WDT);

    /* Cross +4000 ms -> soft restart requested cleanly. */
    assert(comp971_supervisor_policy_step(
               &ctx, true, t0 + 4000U, t0, 20U, 20U,
               &last_reset_ms, &loop_count, &stall_ms, &trig) ==
           COMP971_SUP_ACTION_REQUEST_SOFT_RESTART);
    assert(stall_ms == 2000U);

    /* Cross +6000 ms -> escalate to hard reset cleanly. */
    assert(comp971_supervisor_policy_step(
               &ctx, true, t0 + 6000U, t0, 20U, 20U,
               &last_reset_ms, &loop_count, &stall_ms, &trig) ==
           COMP971_SUP_ACTION_HARD_RESET);
    assert(stall_ms == 4000U);
}

int main(void)
{
    test_normal_operation_feeds_wdt();
    test_soft_restart_requested_before_hard_reset();
    test_soft_recovery_success_with_block_reset();
    test_escalates_to_hard_reset_after_grace_timeout();
    test_block_progress_stall_sets_flag();
    test_reset_loop_guard_holds_and_recovers_after_60s();
    test_uint32_ms_wraparound();
    printf("PASS: c_unit test_supervisor_policy (7/7 suites)\n");
    return 0;
}
