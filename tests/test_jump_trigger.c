/* SPDX-License-Identifier: GPL-3.0-only */
/* Jump trigger gating in the real robot_logic_update; does not validate RF decoding of CH3. */
#include "state_estimator.h"
#include "bsp_dbus.h"
#include "bsp_imu.h"
#include "dm4310.h"
#include "jc_motor.h"
#include "jump_ctrl.h"
#include "leg_kinematics.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
dbus_data_t g_rc;
imu_t imu;
dm4310_fb_t dm_fb[5];
jc_feedback_t g_motor_fb[7];
static uint32_t tick;
uint32_t HAL_GetTick(void) { return tick; }
void leg_fk(float a,float b,leg_state_t *out)
{ (void)a;(void)b;memset(out,0,sizeof *out); }

/* Hold the current stick values for ms milliseconds of main-loop iterations. */
static void hold(uint32_t ms)
{
    for (uint32_t t = 0; t < ms; ++t) { ++tick; robot_logic_update(); }
}
static void center_and_arm(void)
{
    memset(g_rc.ch, 0, sizeof g_rc.ch);
    g_state.v_wheel_L = g_state.v_wheel_R = 0.0f;
    hold(5U);
    assert(g_state.robot_state == ROBOT_DRIVE && g_state.pos_hold_active);
}

int main(void)
{
    g_rc.sw1 = 1;
    /* CH3 already deflected when DRIVE is entered: never armed, never triggers. */
    g_state.robot_state = ROBOT_BALANCE; g_rc.ch[3] = 600;
    hold(500U);
    assert(g_state.robot_state == ROBOT_DRIVE);

    /* Centered, then held past the threshold for JUMP_RC_HOLD_MS. */
    center_and_arm();
    g_rc.ch[3] = 600; hold(JUMP_RC_HOLD_MS);
    assert(g_state.robot_state == ROBOT_DRIVE);
    hold(2U);
    assert(g_state.robot_state == ROBOT_JUMP);
    assert(g_state.target_v == 0 && g_state.target_turn == 0 && !g_state.pos_hold_active);
    /* Sticks are ignored while jumping. */
    g_rc.ch[0] = 350; g_rc.ch[1] = 350; hold(20U);
    assert(g_state.robot_state == ROBOT_JUMP && g_state.target_v == 0 && g_state.target_turn == 0);
    g_rc.ch[0] = 0; g_rc.ch[1] = 0;

    /* Jump ends (controller hands back BALANCE) with CH3 still held: no second jump. */
    g_state.robot_state = ROBOT_BALANCE; hold(500U);
    assert(g_state.robot_state == ROBOT_DRIVE);
    /* Re-centre, then the other direction works too. */
    center_and_arm();
    g_rc.ch[3] = -600; hold(JUMP_RC_HOLD_MS + 2U);
    assert(g_state.robot_state == ROBOT_JUMP);

    /* STOP wins during a jump. */
    g_rc.sw1 = 0; hold(1U);
    assert(g_state.robot_state == ROBOT_ESTOP);
    g_rc.sw1 = 1; g_rc.ch[3] = 0; hold(1U);
    assert(g_state.robot_state == ROBOT_STANDUP);
    g_state.robot_state = ROBOT_BALANCE;

    /* A short spike (one corrupt frame) does not trigger; the hold timer restarts. */
    center_and_arm();
    g_rc.ch[3] = 544; hold(JUMP_RC_HOLD_MS - 20U);
    g_rc.ch[3] = 109; hold(10U);
    g_rc.ch[3] = 544; hold(JUMP_RC_HOLD_MS - 20U);
    assert(g_state.robot_state == ROBOT_DRIVE);
    /* Between re-arm and trigger thresholds nothing happens. */
    g_rc.ch[3] = 400; hold(500U);
    assert(g_state.robot_state == ROBOT_DRIVE);

    /* Refused while driving, turning, rolling or with jump torque disabled; each refusal
     * consumes the request, so CH3 must be re-centred. */
    center_and_arm(); g_rc.ch[0] = 100; g_rc.ch[3] = 600; hold(300U);
    assert(g_state.robot_state == ROBOT_DRIVE);
    center_and_arm(); g_rc.ch[1] = 100; g_rc.ch[3] = 600; hold(300U);
    assert(g_state.robot_state == ROBOT_DRIVE);
    center_and_arm(); g_state.v_wheel_R = -0.5f; g_rc.ch[3] = 600; hold(300U);
    assert(g_state.robot_state == ROBOT_DRIVE);
    g_state.v_wheel_R = 0.0f; hold(300U);
    assert(g_state.robot_state == ROBOT_DRIVE);
    center_and_arm(); jump_tau = 0.0f; g_rc.ch[3] = 600; hold(300U);
    assert(g_state.robot_state == ROBOT_DRIVE);
    jump_tau = JUMP_TAU_DEFAULT;
    center_and_arm(); g_rc.ch[3] = 600; hold(JUMP_RC_HOLD_MS + 2U);
    assert(g_state.robot_state == ROBOT_JUMP);

    puts("jump trigger: arming, hold time, refusals and STOP priority passed (no receiver hardware)");
    return 0;
}
