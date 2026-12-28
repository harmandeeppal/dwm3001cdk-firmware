#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

#include "comp971_uwb_recovery.h"

static void test_controlee_recovers_after_two_valid_post_restart_rounds(void)
{
    struct comp971_uwb_recovery_ctx ctx;
    struct comp971_uwb_cb_progress prog;
    comp971_uwb_recovery_init(&ctx, &prog);
    comp971_uwb_recovery_on_session_started(&ctx, &prog);

    /* Not stalled before 5000 + 500 ms jitter. */
    assert(comp971_uwb_recovery_step(&ctx, &prog, true, 6499U, 1000U, 500U) ==
           COMP971_REC_ACTION_NONE);

    /* Stall hits at 5500 ms elapsed -> triggers stage-2 MAC restart (attempt 1). */
    assert(comp971_uwb_recovery_step(&ctx, &prog, true, 6500U, 1000U, 500U) ==
           COMP971_REC_ACTION_STAGE2_RESTART);
    assert(ctx.attempts == 1U);
    assert(comp971_uwb_recovery_on_restart_result(&ctx, &prog, 6500U, true) ==
           COMP971_REC_ACTION_NONE);
    assert(ctx.state == COMP971_REC_COOLDOWN);

    /* Two valid Controlee callbacks arrive in the new session cookie. */
    comp971_uwb_recovery_on_ranging_cb(&prog, ctx.session_cookie, true);
    assert(comp971_uwb_recovery_step(&ctx, &prog, true, 6700U, 6700U, 500U) ==
           COMP971_REC_ACTION_NONE);
    assert(ctx.state == COMP971_REC_COOLDOWN);
    assert(ctx.consecutive_valid == 1U);

    comp971_uwb_recovery_on_ranging_cb(&prog, ctx.session_cookie, true);
    assert(comp971_uwb_recovery_step(&ctx, &prog, true, 6900U, 6900U, 500U) ==
           COMP971_REC_ACTION_NONE);
    assert(ctx.state == COMP971_REC_IDLE);
    assert(ctx.attempts == 0U);
    assert(ctx.consecutive_valid == 0U);
}

static void test_intervening_failure_resets_cooldown_streak(void)
{
    struct comp971_uwb_recovery_ctx ctx;
    struct comp971_uwb_cb_progress prog;
    comp971_uwb_recovery_init(&ctx, &prog);

    assert(comp971_uwb_recovery_step(&ctx, &prog, true, 5000U, 0U, 0U) ==
           COMP971_REC_ACTION_STAGE2_RESTART);
    assert(comp971_uwb_recovery_on_restart_result(&ctx, &prog, 5000U, true) ==
           COMP971_REC_ACTION_NONE);

    /* 1 valid, then 1 invalid -> streak broken, stays in COOLDOWN. */
    comp971_uwb_recovery_on_ranging_cb(&prog, ctx.session_cookie, true);
    (void)comp971_uwb_recovery_step(&ctx, &prog, true, 5200U, 5200U, 0U);
    assert(ctx.consecutive_valid == 1U);

    comp971_uwb_recovery_on_ranging_cb(&prog, ctx.session_cookie, false);
    (void)comp971_uwb_recovery_step(&ctx, &prog, true, 5400U, 5400U, 0U);
    assert(ctx.state == COMP971_REC_COOLDOWN);
    assert(ctx.consecutive_valid == 0U);

    /* 2 fresh consecutive valid rounds recover cleanly. */
    comp971_uwb_recovery_on_ranging_cb(&prog, ctx.session_cookie, true);
    (void)comp971_uwb_recovery_step(&ctx, &prog, true, 5600U, 5600U, 0U);
    comp971_uwb_recovery_on_ranging_cb(&prog, ctx.session_cookie, true);
    (void)comp971_uwb_recovery_step(&ctx, &prog, true, 5800U, 5800U, 0U);
    assert(ctx.state == COMP971_REC_IDLE);
    assert(ctx.attempts == 0U);
}

static void test_stale_pre_restart_cookie_ignored(void)
{
    struct comp971_uwb_recovery_ctx ctx;
    struct comp971_uwb_cb_progress prog;
    comp971_uwb_recovery_init(&ctx, &prog);
    const uint32_t old_cookie = ctx.session_cookie;

    assert(comp971_uwb_recovery_step(&ctx, &prog, true, 5000U, 0U, 0U) ==
           COMP971_REC_ACTION_STAGE2_RESTART);
    assert(comp971_uwb_recovery_on_restart_result(&ctx, &prog, 5000U, true) ==
           COMP971_REC_ACTION_NONE);

    comp971_uwb_recovery_on_ranging_cb(&prog, old_cookie, true);
    comp971_uwb_recovery_on_ranging_cb(&prog, old_cookie, true);
    assert(comp971_uwb_recovery_step(&ctx, &prog, true, 5400U, 5400U, 0U) ==
           COMP971_REC_ACTION_NONE);
    assert(ctx.state == COMP971_REC_COOLDOWN);
    assert(ctx.consecutive_valid == 0U);
}

static void test_max_attempts_enters_hold_and_recovers_after_30s(void)
{
    struct comp971_uwb_recovery_ctx ctx;
    struct comp971_uwb_cb_progress prog;
    comp971_uwb_recovery_init(&ctx, &prog);

    /* Attempt 1: IDLE -> restart ok -> COOLDOWN. */
    assert(comp971_uwb_recovery_step(&ctx, &prog, true, 5000U, 0U, 0U) ==
           COMP971_REC_ACTION_STAGE2_RESTART);
    assert(comp971_uwb_recovery_on_restart_result(&ctx, &prog, 5000U, true) ==
           COMP971_REC_ACTION_NONE);

    /* Cooldown expires -> attempt 2, BACKOFF. */
    assert(comp971_uwb_recovery_step(&ctx, &prog, true, 10000U, 0U, 0U) ==
           COMP971_REC_ACTION_NONE);
    assert(ctx.state == COMP971_REC_BACKOFF);
    assert(ctx.attempts == 2U);

    /* Backoff expires -> restart ok -> COOLDOWN. */
    assert(comp971_uwb_recovery_step(&ctx, &prog, true, 12000U, 0U, 0U) ==
           COMP971_REC_ACTION_STAGE2_RESTART);
    assert(comp971_uwb_recovery_on_restart_result(&ctx, &prog, 12000U, true) ==
           COMP971_REC_ACTION_NONE);

    /* Second cooldown expires -> attempt 3 -> ENTER_HOLD. */
    assert(comp971_uwb_recovery_step(&ctx, &prog, true, 17000U, 0U, 0U) ==
           COMP971_REC_ACTION_ENTER_HOLD);
    assert(ctx.state == COMP971_REC_HOLD);
    assert(ctx.attempts == COMP971_REC_MAX_ATTEMPTS);

    /* Stays in HOLD until full 30 s elapsed. */
    assert(comp971_uwb_recovery_step(&ctx, &prog, true, 46999U, 0U, 0U) ==
           COMP971_REC_ACTION_NONE);
    assert(ctx.state == COMP971_REC_HOLD);

    assert(comp971_uwb_recovery_step(&ctx, &prog, true, 47000U, 0U, 0U) ==
           COMP971_REC_ACTION_NONE);
    assert(ctx.state == COMP971_REC_IDLE);
    assert(ctx.attempts == 0U);
}

static void test_restart_failures_bound_attempts_into_hold(void)
{
    struct comp971_uwb_recovery_ctx ctx;
    struct comp971_uwb_cb_progress prog;
    comp971_uwb_recovery_init(&ctx, &prog);

    /* Attempt 1 fails in IDLE -> BACKOFF. */
    assert(comp971_uwb_recovery_step(&ctx, &prog, true, 5000U, 0U, 0U) ==
           COMP971_REC_ACTION_STAGE2_RESTART);
    assert(comp971_uwb_recovery_on_restart_result(&ctx, &prog, 5000U, false) ==
           COMP971_REC_ACTION_NONE);
    assert(ctx.state == COMP971_REC_BACKOFF);
    assert(ctx.attempts == 1U);

    /* Attempt 2 fails in BACKOFF -> BACKOFF. */
    assert(comp971_uwb_recovery_step(&ctx, &prog, true, 7000U, 0U, 0U) ==
           COMP971_REC_ACTION_STAGE2_RESTART);
    assert(comp971_uwb_recovery_on_restart_result(&ctx, &prog, 7000U, false) ==
           COMP971_REC_ACTION_NONE);
    assert(ctx.state == COMP971_REC_BACKOFF);
    assert(ctx.attempts == 2U);

    /* Attempt 3 fails in BACKOFF -> ENTER_HOLD. */
    assert(comp971_uwb_recovery_step(&ctx, &prog, true, 9000U, 0U, 0U) ==
           COMP971_REC_ACTION_STAGE2_RESTART);
    assert(comp971_uwb_recovery_on_restart_result(&ctx, &prog, 9000U, false) ==
           COMP971_REC_ACTION_ENTER_HOLD);
    assert(ctx.state == COMP971_REC_HOLD);
    assert(ctx.attempts == 3U);
}

static void test_jitter_threshold_and_uint32_wraparound(void)
{
    struct comp971_uwb_recovery_ctx ctx;
    struct comp971_uwb_cb_progress prog;
    comp971_uwb_recovery_init(&ctx, &prog);

    const uint32_t last_cb_ms = 0xFFFFF000U;
    /* 4096 ms + 2153 ms = 6249 ms (< 5000 + 1250 ms). */
    assert(comp971_uwb_recovery_step(&ctx, &prog, true, 0x00000869U, last_cb_ms, 1250U) ==
           COMP971_REC_ACTION_NONE);
    /* 4096 ms + 2154 ms = 6250 ms (== 5000 + 1250 ms). */
    assert(comp971_uwb_recovery_step(&ctx, &prog, true, 0x0000086AU, last_cb_ms, 1250U) ==
           COMP971_REC_ACTION_STAGE2_RESTART);
}

static void test_null_pointer_safety(void)
{
    comp971_uwb_recovery_init(NULL, NULL);
    comp971_uwb_recovery_on_session_started(NULL, NULL);
    comp971_uwb_recovery_on_ranging_cb(NULL, 100U, true);
    assert(comp971_uwb_recovery_step(NULL, NULL, true, 10000U, 0U, 0U) ==
           COMP971_REC_ACTION_NONE);
    assert(comp971_uwb_recovery_on_restart_result(NULL, NULL, 10000U, true) ==
           COMP971_REC_ACTION_NONE);
}

int main(void)
{
    test_controlee_recovers_after_two_valid_post_restart_rounds();
    test_intervening_failure_resets_cooldown_streak();
    test_stale_pre_restart_cookie_ignored();
    test_max_attempts_enters_hold_and_recovers_after_30s();
    test_restart_failures_bound_attempts_into_hold();
    test_jitter_threshold_and_uint32_wraparound();
    test_null_pointer_safety();
    printf("PASS: c_unit test_uwb_recovery (7/7 suites)\n");
    return 0;
}
