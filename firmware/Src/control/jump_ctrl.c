/* SPDX-License-Identifier: GPL-3.0-only */
#include "jump_ctrl.h"
#include "leg_kinematics.h"
#include <math.h>

float jump_tau = JUMP_TAU_DEFAULT;

static JumpPhase_e  phase = JUMP_IDLE;
static JumpResult_e result = JUMP_END_NONE;
static JumpResult_e pending_result;   /* LAND 结束时写入 result */
static uint32_t t_phase;              /* 当前阶段起始时刻 */
static uint32_t t_hold;               /* 下蹲到位条件开始成立的时刻 */
static uint8_t  holding;
static uint8_t  sync_ticks;
static float    kp_thrust;

/* 腿长 l 对应的大腿角 (rad，竖直向下为 0)。与 leg_ik 同一几何，但不做软限位检查，
 * 因为下蹲时自重下沉可能略超出软限位。 */
static float thigh_angle(float l)
{
    float a  = (L1 * L1 - L2 * L2 + l * l) / (2.0f * l);
    float h2 = L1 * L1 - a * a;
    if (h2 < 0.0f) h2 = 0.0f;
    return atan2f(sqrtf(h2), a);
}

static void enter(JumpPhase_e next, uint32_t now_ms)
{
    phase = next;
    t_phase = now_ms;
    holding = 0;
    sync_ticks = JUMP_SYNC_TICKS;
}

static void finish(JumpResult_e why, jump_cmd_t *cmd)
{
    phase = JUMP_IDLE;
    result = why;
    cmd->done = 1;
}

static uint8_t length_valid(float l)
{
    return isfinite(l) && l >= JUMP_L_VALID_MIN && l <= JUMP_L_VALID_MAX;
}

void jump_ctrl_reset(void)
{
    phase = JUMP_IDLE;
    result = JUMP_END_NONE;
    holding = 0;
    sync_ticks = 0;
    kp_thrust = 0.0f;
}

void jump_ctrl_start(uint32_t now_ms)
{
    jump_ctrl_reset();
    pending_result = JUMP_END_OK;
    enter(JUMP_CROUCH, now_ms);
}

JumpPhase_e jump_ctrl_phase(void) { return phase; }
JumpResult_e jump_ctrl_result(void) { return result; }

void jump_ctrl_step(uint32_t now_ms, float l_L, float l_R, uint8_t upright_ok,
                    float hold_kp, float hold_kd, jump_cmd_t *cmd)
{
    float l_min = (l_L < l_R) ? l_L : l_R;
    float l_max = (l_L > l_R) ? l_L : l_R;

    /* 默认输出：常规增益保持蹬伸终点腿长，平衡环有效。 */
    cmd->leg_len = JUMP_L_EXT;
    cmd->kp = hold_kp;
    cmd->kd = hold_kd;
    cmd->wheel_enable = 1;
    cmd->sync = 0;
    cmd->done = 0;

    if (phase == JUMP_IDLE) {
        cmd->done = 1;
        return;
    }
    if (!length_valid(l_L) || !length_valid(l_R)) {
        finish(JUMP_END_BAD_GEOMETRY, cmd);
        return;
    }

    if (phase == JUMP_CROUCH) {
        uint8_t arrived = (l_max <= JUMP_L_CROUCH + JUMP_CROUCH_TOL) &&
                          (l_max - l_min <= JUMP_LR_TOL) && upright_ok;
        if (!arrived) {
            holding = 0;
        } else if (!holding) {
            holding = 1;
            t_hold = now_ms;
        }
        if (holding && (now_ms - t_hold) >= JUMP_T_CROUCH_HOLD) {
            /* 用蹲得更深的那条腿算关节误差，使两腿起始力矩都不超过设定值。 */
            float err0 = thigh_angle(l_min) - thigh_angle(JUMP_L_EXT);
            float tau = jump_tau;
            if (!(tau >= JUMP_TAU_MIN)) {    /* 同时拦截 NaN */
                finish(JUMP_END_TAU_TOO_LOW, cmd);
                return;
            }
            if (tau > JUMP_TAU_MAX) tau = JUMP_TAU_MAX;
            if (err0 < JUMP_ERR_MIN) {
                finish(JUMP_END_BAD_GEOMETRY, cmd);
                return;
            }
            kp_thrust = tau / err0;
            if (kp_thrust > JUMP_KP_MAX) kp_thrust = JUMP_KP_MAX;
            enter(JUMP_THRUST, now_ms);
        } else if ((now_ms - t_phase) >= JUMP_T_CROUCH_MAX) {
            finish(JUMP_END_CROUCH_TIMEOUT, cmd);
            return;
        } else {
            cmd->leg_len = JUMP_L_CROUCH;
        }
    }

    if (phase == JUMP_THRUST) {
        if (l_max >= JUMP_L_EXT - JUMP_EXT_REACH) {
            enter(JUMP_FLIGHT, now_ms);
        } else if ((now_ms - t_phase) >= JUMP_T_THRUST_MAX) {
            /* 没伸到位说明没离地：保持平衡环，不进入腾空。 */
            pending_result = JUMP_END_THRUST_TIMEOUT;
            enter(JUMP_LAND, now_ms);
        } else {
            cmd->kp = kp_thrust;
            cmd->kd = 0.0f;
        }
    }

    if (phase == JUMP_FLIGHT) {
        float compression = JUMP_L_EXT - 0.5f * (l_L + l_R);
        uint32_t elapsed = now_ms - t_phase;
        if (elapsed >= JUMP_T_FLIGHT_MIN && compression >= JUMP_TD_COMP) {
            enter(JUMP_LAND, now_ms);
        } else if (elapsed >= JUMP_T_FLIGHT_MAX) {
            pending_result = JUMP_END_FLIGHT_TIMEOUT;
            enter(JUMP_LAND, now_ms);
        } else {
            cmd->kp = JUMP_LAND_KP;
            cmd->kd = JUMP_LAND_KD;
            cmd->wheel_enable = 0;
        }
    }

    if (phase == JUMP_LAND) {
        if ((now_ms - t_phase) >= JUMP_T_SETTLE) {
            finish(pending_result, cmd);
            return;
        }
        cmd->kp = JUMP_LAND_KP;
        cmd->kd = JUMP_LAND_KD;
    }

    /* 蹬伸全程及每次阶段切换后的几拍，四个关节同拍下发，避免左右腿起跳不同步。 */
    if (phase == JUMP_THRUST) {
        cmd->sync = 1;
    }
    if (sync_ticks > 0U) {
        cmd->sync = 1;
        sync_ticks--;
    }
}
