/* SPDX-License-Identifier: GPL-3.0-only */
/* Jump phases through the real balance_ctrl_update: joint targets, gains and wheel gating.
 * Synthetic feedback only; no dynamics, CAN or hardware. */
#include "balance_ctrl.h"
#include "dm4310.h"
#include "jump_ctrl.h"
#include "leg_kinematics.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>

dm4310_fb_t dm_fb[5];
static uint32_t tick;
uint32_t HAL_GetTick(void) { return tick; }

static RobotState_e st;
static float tau[4], pos[4], vel[4], tw[2];
static float kp, kd;
static uint8_t sync_flag, overridden;

static void update(float leg_now, float theta)
{
    tick += 2U;
    balance_ctrl_update(&st, 0.0f, 0.0f, IDEAL_LEG_L, leg_now, 0.0f, leg_now, 0.0f,
                        theta, 0.0f, 0.0f, 0.0f, 0.0f,
                        &tau[0], &tau[1], &tau[2], &tau[3],
                        &pos[0], &pos[1], &pos[2], &pos[3],
                        &vel[0], &vel[1], &vel[2], &vel[3], &tw[0], &tw[1]);
    kp = leg_pos_kp; kd = leg_pos_kd; sync_flag = 0;
    overridden = balance_ctrl_jump_gains(&kp, &kd, &sync_flag);
    /* The jump never uses joint torque feed-forward or MIT velocity targets. */
    if (st != ROBOT_STANDUP)
        for (int i = 0; i < 4; ++i) assert(tau[i] == 0.0f && vel[i] == 0.0f);
}
static void run(uint32_t ms, float leg_now, float theta)
{
    for (uint32_t t = 0; t < ms; t += 2U) update(leg_now, theta);
}
static void expect_leg_target(float l)
{
    float tf, tb;
    assert(leg_ik(l, 0.0f, &tf, &tb) == 0);
    assert(fabsf(pos[0] - tf) < 1e-5f && fabsf(pos[1] + tb) < 1e-5f);
    assert(fabsf(pos[2] - tf) < 1e-5f && fabsf(pos[3] + tb) < 1e-5f);
}
static void stand_up(void)
{
    float tf, tb;
    assert(leg_ik(IDEAL_LEG_L, 0.0f, &tf, &tb) == 0);
    dm_fb[DM_ID_L_FRONT].pos = tf;  dm_fb[DM_ID_L_BACK].pos = -tb;
    dm_fb[DM_ID_R_FRONT].pos = tf;  dm_fb[DM_ID_R_BACK].pos = -tb;
    balance_ctrl_reset();
    st = ROBOT_STANDUP;
    update(IDEAL_LEG_L, 0.0f);
    assert(st == ROBOT_BALANCE);
    st = ROBOT_DRIVE;
    update(IDEAL_LEG_L, 0.0f);
    assert(st == ROBOT_DRIVE && !overridden);
    expect_leg_target(IDEAL_LEG_L);
}

int main(void)
{
    const float lean = 0.05f;   /* within JUMP_UPRIGHT_TH; gives a non-zero balance wheel torque */
    jump_tau = JUMP_TAU_DEFAULT;
    stand_up();
    update(IDEAL_LEG_L, lean);
    const float tw_balance = tw[0];
    assert(tw_balance != 0.0f && tw[1] == -tw_balance);

    /* CROUCH: normal leg gains, crouch target, balance torque unchanged. */
    st = ROBOT_JUMP;
    update(IDEAL_LEG_L, lean);
    assert(st == ROBOT_JUMP && overridden && jump_ctrl_phase() == JUMP_CROUCH);
    assert(kp == leg_pos_kp && kd == leg_pos_kd && tw[0] == tw_balance);
    expect_leg_target(JUMP_L_CROUCH);

    /* Leaning too far blocks the thrust even when crouched. */
    run(JUMP_T_CROUCH_HOLD + 50U, 88.0f, JUMP_UPRIGHT_TH + 0.05f);
    assert(jump_ctrl_phase() == JUMP_CROUCH);

    /* THRUST: extension target, stiffness only, synchronous send, wheels still balancing. */
    run(JUMP_T_CROUCH_HOLD + 4U, 88.0f, lean);
    assert(jump_ctrl_phase() == JUMP_THRUST && overridden && sync_flag);
    assert(kd == 0.0f && kp > 0.0f && kp <= JUMP_KP_MAX && tw[0] == tw_balance);
    expect_leg_target(JUMP_L_EXT);

    /* FLIGHT: wheel torque forced to zero although the balance loop still sees a lean. */
    update(JUMP_L_EXT, lean);
    assert(jump_ctrl_phase() == JUMP_FLIGHT && overridden);
    assert(tw[0] == 0.0f && tw[1] == 0.0f && kp == JUMP_LAND_KP && kd == JUMP_LAND_KD);
    expect_leg_target(JUMP_L_EXT);
    run(100U, JUMP_L_EXT, lean);
    assert(jump_ctrl_phase() == JUMP_FLIGHT && tw[0] == 0.0f && tw[1] == 0.0f);

    /* LAND: balance torque returns; then the state is handed back to BALANCE. */
    update(JUMP_L_EXT - 4.0f, lean);
    assert(jump_ctrl_phase() == JUMP_LAND && tw[0] == tw_balance && tw[1] == -tw_balance);
    run(JUMP_T_SETTLE - 4U, JUMP_L_EXT - 4.0f, lean);
    assert(st == ROBOT_JUMP);
    run(8U, JUMP_L_EXT - 4.0f, lean);
    assert(st == ROBOT_BALANCE && !overridden && jump_ctrl_result() == JUMP_END_OK);
    expect_leg_target(IDEAL_LEG_L);

    /* A second jump restarts from CROUCH. */
    st = ROBOT_DRIVE; update(IDEAL_LEG_L, 0.0f);
    st = ROBOT_JUMP;  update(IDEAL_LEG_L, 0.0f);
    assert(jump_ctrl_phase() == JUMP_CROUCH && jump_ctrl_result() == JUMP_END_NONE);
    expect_leg_target(JUMP_L_CROUCH);

    /* Implausible leg feedback aborts straight back to the normal balance outputs. */
    update(0.0f, 0.0f);
    assert(st == ROBOT_BALANCE && !overridden && jump_ctrl_result() == JUMP_END_BAD_GEOMETRY);
    expect_leg_target(IDEAL_LEG_L);

    puts("jump in balance controller: targets, gains, wheel gating and hand-back passed (synthetic feedback)");
    return 0;
}
