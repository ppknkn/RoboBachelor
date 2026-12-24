/* SPDX-License-Identifier: GPL-3.0-only */
/* Jump phase machine on synthetic leg lengths; no dynamics, motors or hardware. */
#include "jump_ctrl.h"
#include "leg_kinematics.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>

#define HOLD_KP 20.0f
#define HOLD_KD 1.0f
#define L_CROUCHED 88.0f

static uint32_t now;
static jump_cmd_t cmd;

static void step(float l_L, float l_R, uint8_t upright)
{
    now += 2U;
    jump_ctrl_step(now, l_L, l_R, upright, HOLD_KP, HOLD_KD, &cmd);
}
static void run(uint32_t ms, float l_L, float l_R, uint8_t upright)
{
    for (uint32_t t = 0; t < ms && !cmd.done; t += 2U) step(l_L, l_R, upright);
}
static float joint_travel(float l_from, float l_to)
{
    float f0, b0, f1, b1;
    assert(leg_ik(l_from, 0.0f, &f0, &b0) == 0 && leg_ik(l_to, 0.0f, &f1, &b1) == 0);
    return f0 - f1;
}
/* Start a jump and hold a crouched, upright pose until THRUST begins. */
static void crouch_into_thrust(void)
{
    jump_ctrl_start(now);
    cmd.done = 0;
    run(100U, 102.0f, 102.0f, 1);
    assert(jump_ctrl_phase() == JUMP_CROUCH && jump_ctrl_result() == JUMP_END_NONE);
    assert(cmd.leg_len == JUMP_L_CROUCH && cmd.kp == HOLD_KP && cmd.kd == HOLD_KD && cmd.wheel_enable);
    run(JUMP_T_CROUCH_HOLD - 2U, L_CROUCHED, L_CROUCHED, 1);
    assert(jump_ctrl_phase() == JUMP_CROUCH);
    run(6U, L_CROUCHED, L_CROUCHED, 1);
    assert(jump_ctrl_phase() == JUMP_THRUST);
}

static void test_full_sequence(uint32_t start_tick)
{
    now = start_tick;
    jump_tau = JUMP_TAU_DEFAULT;
    crouch_into_thrust();
    /* Thrust is a position step with stiffness only: start torque equals jump_tau. */
    float err0 = joint_travel(L_CROUCHED, JUMP_L_EXT);
    assert(cmd.leg_len == JUMP_L_EXT && cmd.kd == 0.0f && cmd.wheel_enable && cmd.sync && !cmd.done);
    assert(fabsf(cmd.kp * err0 - JUMP_TAU_DEFAULT) < 0.03f);
    run(20U, 100.0f, 100.0f, 1);
    assert(jump_ctrl_phase() == JUMP_THRUST && cmd.sync);

    step(JUMP_L_EXT - 1.0f, JUMP_L_EXT - 6.0f, 1);   /* one leg reaches the end first */
    assert(jump_ctrl_phase() == JUMP_FLIGHT);
    assert(!cmd.wheel_enable && cmd.kp == JUMP_LAND_KP && cmd.kd == JUMP_LAND_KD && cmd.sync);
    /* Compression right after take-off is ignored until JUMP_T_FLIGHT_MIN. */
    run(JUMP_T_FLIGHT_MIN - 4U, JUMP_L_EXT - 5.0f, JUMP_L_EXT - 5.0f, 1);
    assert(jump_ctrl_phase() == JUMP_FLIGHT);
    run(100U, JUMP_L_EXT + 0.5f, JUMP_L_EXT + 0.5f, 1);
    assert(jump_ctrl_phase() == JUMP_FLIGHT && !cmd.wheel_enable && !cmd.sync);

    step(JUMP_L_EXT - 5.0f, JUMP_L_EXT - 1.0f, 0);   /* average compression 3 mm: touchdown */
    assert(jump_ctrl_phase() == JUMP_LAND && cmd.wheel_enable && cmd.leg_len == JUMP_L_EXT);
    assert(cmd.kp == JUMP_LAND_KP && cmd.kd == JUMP_LAND_KD);
    run(JUMP_T_SETTLE - 4U, 108.0f, 108.0f, 0);
    assert(jump_ctrl_phase() == JUMP_LAND && !cmd.done);
    run(8U, 108.0f, 108.0f, 0);
    assert(cmd.done && jump_ctrl_phase() == JUMP_IDLE && jump_ctrl_result() == JUMP_END_OK);
}

static void test_crouch_gates(void)
{
    /* Never crouched. */
    now = 0; jump_ctrl_start(now); cmd.done = 0;
    run(JUMP_T_CROUCH_MAX + 10U, 100.0f, 100.0f, 1);
    assert(cmd.done && jump_ctrl_result() == JUMP_END_CROUCH_TIMEOUT);
    /* Crouched but body not upright. */
    jump_ctrl_start(now); cmd.done = 0;
    run(JUMP_T_CROUCH_MAX + 10U, L_CROUCHED, L_CROUCHED, 0);
    assert(cmd.done && jump_ctrl_result() == JUMP_END_CROUCH_TIMEOUT);
    /* Crouched but left/right mismatch. */
    jump_ctrl_start(now); cmd.done = 0;
    run(JUMP_T_CROUCH_MAX + 10U, 86.0f, 93.5f, 1);
    assert(cmd.done && jump_ctrl_result() == JUMP_END_CROUCH_TIMEOUT);
    /* The hold timer restarts when the condition drops out. */
    jump_ctrl_start(now); cmd.done = 0;
    run(JUMP_T_CROUCH_HOLD - 10U, L_CROUCHED, L_CROUCHED, 1);
    step(L_CROUCHED, L_CROUCHED, 0);
    run(JUMP_T_CROUCH_HOLD - 10U, L_CROUCHED, L_CROUCHED, 1);
    assert(jump_ctrl_phase() == JUMP_CROUCH);
    run(20U, L_CROUCHED, L_CROUCHED, 1);
    assert(jump_ctrl_phase() == JUMP_THRUST);
    jump_ctrl_reset();
}

static void test_timeouts(void)
{
    /* Thrust never reaches the end: treated as not airborne, wheels stay enabled. */
    now = 5000U; jump_tau = JUMP_TAU_DEFAULT;
    crouch_into_thrust();
    for (uint32_t t = 0; t < JUMP_T_THRUST_MAX + JUMP_T_SETTLE + 20U && !cmd.done; t += 2U) {
        step(100.0f, 100.0f, 1);
        assert(jump_ctrl_phase() != JUMP_FLIGHT && (cmd.done || cmd.wheel_enable));
    }
    assert(cmd.done && jump_ctrl_result() == JUMP_END_THRUST_TIMEOUT);
    /* No touchdown detected: wheels come back after JUMP_T_FLIGHT_MAX. */
    crouch_into_thrust();
    step(JUMP_L_EXT, JUMP_L_EXT, 1);
    assert(jump_ctrl_phase() == JUMP_FLIGHT);
    run(JUMP_T_FLIGHT_MAX - 4U, JUMP_L_EXT + 0.2f, JUMP_L_EXT + 0.2f, 1);
    assert(jump_ctrl_phase() == JUMP_FLIGHT && !cmd.wheel_enable);
    run(8U, JUMP_L_EXT + 0.2f, JUMP_L_EXT + 0.2f, 1);
    assert(jump_ctrl_phase() == JUMP_LAND && cmd.wheel_enable);
    run(JUMP_T_SETTLE + 10U, JUMP_L_EXT, JUMP_L_EXT, 1);
    assert(cmd.done && jump_ctrl_result() == JUMP_END_FLIGHT_TIMEOUT);
}

static void test_torque_limits(void)
{
    float err0 = joint_travel(L_CROUCHED, JUMP_L_EXT);
    now = 0; jump_tau = 100.0f;                       /* clamped to JUMP_TAU_MAX */
    crouch_into_thrust();
    assert(cmd.kp * err0 <= JUMP_TAU_MAX + 0.05f && cmd.kp * err0 > JUMP_TAU_MAX - 0.05f);
    assert(cmd.kp <= JUMP_KP_MAX);
    jump_ctrl_reset();
    /* Uneven crouch: stiffness comes from the deeper leg, so neither leg starts above the limit. */
    jump_ctrl_start(now); cmd.done = 0;
    run(JUMP_T_CROUCH_HOLD + 6U, 87.6f, 92.0f, 1);
    assert(jump_ctrl_phase() == JUMP_THRUST);
    assert(cmd.kp * joint_travel(87.6f, JUMP_L_EXT) <= JUMP_TAU_MAX + 0.05f);
    assert(cmd.kp * joint_travel(92.0f, JUMP_L_EXT) < JUMP_TAU_MAX - 0.3f);
    jump_ctrl_reset();

    const float too_low[] = {0.0f, 0.5f, -3.0f, NAN};
    for (unsigned i = 0; i < sizeof too_low / sizeof too_low[0]; ++i) {
        jump_tau = too_low[i];
        jump_ctrl_start(now); cmd.done = 0;
        run(JUMP_T_CROUCH_HOLD + 20U, L_CROUCHED, L_CROUCHED, 1);
        assert(cmd.done && jump_ctrl_result() == JUMP_END_TAU_TOO_LOW);
    }
    jump_tau = JUMP_TAU_DEFAULT;
}

static void test_bad_inputs(void)
{
    const float bad[] = {0.0f, 20.0f, 300.0f, NAN, INFINITY};
    for (unsigned i = 0; i < sizeof bad / sizeof bad[0]; ++i) {
        now = 0; jump_ctrl_start(now); cmd.done = 0;
        step(bad[i], 100.0f, 1);
        assert(cmd.done && jump_ctrl_result() == JUMP_END_BAD_GEOMETRY);
    }
    /* Stepping while idle asks the caller to leave the jump state. */
    jump_ctrl_reset(); cmd.done = 0;
    step(100.0f, 100.0f, 1);
    assert(cmd.done && jump_ctrl_phase() == JUMP_IDLE);
}

int main(void)
{
    test_full_sequence(1000U);
    test_full_sequence(0xFFFFFF00U);   /* HAL tick wraps during the jump */
    test_crouch_gates();
    test_timeouts();
    test_torque_limits();
    test_bad_inputs();
    puts("jump phases: sequence, gates, timeouts, torque limit and bad inputs passed (synthetic leg lengths only)");
    return 0;
}
