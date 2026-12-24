/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef __JUMP_CTRL_H__
#define __JUMP_CTRL_H__

#include <stdint.h>

/*
 * 跳跃状态机 (ROBOT_JUMP 内部阶段)。纯逻辑，不依赖 HAL，未经实物验证。
 *
 *   CROUCH  下蹲到 JUMP_L_CROUCH，保持平衡；到位且机体直立后进入蹬伸
 *   THRUST  蹬伸：关节位置目标阶跃到 JUMP_L_EXT，刚度 kp = jump_tau / 起始关节误差，kd = 0。
 *           起始力矩约为 jump_tau，随伸展线性降到 0；不使用力矩前馈，
 *           所以即使主循环停发指令 (STOP、卡死)，电机锁存的也只是一个位置目标。
 *   FLIGHT  腾空：腿保持 JUMP_L_EXT，轮力矩清零；靠腿被压缩检测触地
 *   LAND    落地：恢复平衡环，腿用落地增益缓冲，稳定后退出
 *
 * 单位：腿长 mm，力矩 N·m，时间 ms，关节角 rad。
 */

/* ---- 蹬伸力矩 ---- */
#define JUMP_TAU_DEFAULT     3.0f   /* 蹬伸起始力矩默认值 (每台关节电机)，首次试验用的小值 */
#define JUMP_TAU_MAX         7.0f   /* 上限：打印齿轮 (m=2.5, z=31, 齿宽 9 mm) 在 7 N·m 时齿根应力约 22 MPa */
#define JUMP_TAU_MIN         1.0f   /* 低于此值不跳：刚度太低撑不住机身 (静态支撑约 0.7~0.9 N·m)。"JTQ=0" 即禁用跳跃 */
#define JUMP_KP_MAX         60.0f   /* 蹬伸刚度上限 (N·m/rad)，协议上限为 DM_KP_MAX=500 */
#define JUMP_ERR_MIN         0.08f  /* 蹬伸起始关节误差下限 (rad)，小于此值视为没蹲到位 */

/* ---- 腿长目标 ---- */
#define JUMP_L_CROUCH       92.0f   /* 下蹲指令腿长；kp=20 时自重下沉约 4.5 mm，实际约 87.5 */
#define JUMP_L_EXT         114.0f   /* 蹬伸终点兼腾空/落地保持腿长；软限位 123.5，机械极限约 128 */
#define JUMP_L_VALID_MIN    60.0f   /* 正运动学腿长的合理范围，超出则放弃跳跃 */
#define JUMP_L_VALID_MAX   140.0f

/* ---- 阶段判据 ---- */
#define JUMP_CROUCH_TOL      3.0f   /* 两腿都不高于 JUMP_L_CROUCH + 此值 视为蹲到位 */
#define JUMP_LR_TOL          6.0f   /* 左右腿长差上限 */
#define JUMP_T_CROUCH_HOLD   150U   /* 蹲到位且直立需连续保持的时间 */
#define JUMP_T_CROUCH_MAX   1500U   /* 下蹲超时：放弃跳跃 */
#define JUMP_EXT_REACH       2.0f   /* 任一腿达到 JUMP_L_EXT - 此值 视为蹬伸结束 */
#define JUMP_T_THRUST_MAX    200U   /* 蹬伸超时：视为未离地，直接进入 LAND */
#define JUMP_T_FLIGHT_MIN     50U   /* 腾空最短时间，此前不判触地 (离地瞬间腿长收敛到目标约需 kd/kp=30 ms) */
#define JUMP_T_FLIGHT_MAX    600U   /* 腾空超时：强制进入 LAND */
#define JUMP_TD_COMP         2.5f   /* 触地判据：两腿平均压缩量 (mm)。与 JUMP_LAND_KP 绑定：
                                     * kp=20 时 2.5 mm 约对应每电机 0.4 N·m，静态支撑约 0.7~0.9 N·m */
#define JUMP_T_SETTLE        400U   /* 落地后稳定时间 */
#define JUMP_SYNC_TICKS        3U   /* 阶段切换后四关节同拍发送的拍数 */

/* ---- 腾空/落地关节增益 ---- */
#define JUMP_LAND_KP        20.0f
#define JUMP_LAND_KD         0.6f   /* 簧上约 2.3 kg 时阻尼比约 0.7；1.1 m/s 触地时阻尼力矩约 6 N·m */

/* ---- 进入蹬伸前的直立判据 ---- */
#define JUMP_UPRIGHT_TH      0.12f  /* |theta - theta_offset| 上限 (rad) */
#define JUMP_UPRIGHT_DTH     1.5f   /* |dtheta| 上限 (rad/s) */

/* ---- 遥控触发：CH3 (现有控制未使用的第 4 摇杆轴) 任一方向打满 ---- */
#define JUMP_RC_TRIGGER      500    /* |ch3| 超过此值触发 (滤波后量程约 ±650) */
#define JUMP_RC_REARM        150    /* |ch3| 回到此值以内才允许下一次触发 */
#define JUMP_RC_HOLD_MS       60U   /* 需连续保持的时间，过滤单帧误码 */
#define JUMP_RC_STILL_V      0.3f   /* 触发时两轮线速度上限 (m/s) */

typedef enum {
    JUMP_IDLE = 0,
    JUMP_CROUCH,
    JUMP_THRUST,
    JUMP_FLIGHT,
    JUMP_LAND
} JumpPhase_e;

typedef enum {
    JUMP_END_NONE = 0,        /* 尚未结束 */
    JUMP_END_OK,              /* 检测到触地并稳定 */
    JUMP_END_CROUCH_TIMEOUT,  /* 未蹲到位或机体不直立 */
    JUMP_END_BAD_GEOMETRY,    /* 腿长反馈不合理或蹬伸行程不足 */
    JUMP_END_TAU_TOO_LOW,     /* jump_tau 低于 JUMP_TAU_MIN */
    JUMP_END_THRUST_TIMEOUT,  /* 蹬伸未达终点 (力矩不足)，按未离地处理后结束 */
    JUMP_END_FLIGHT_TIMEOUT   /* 未检测到触地，超时后按落地处理结束 */
} JumpResult_e;

typedef struct {
    float   leg_len;       /* 两腿共同的位置目标腿长 (mm) */
    float   kp, kd;        /* 关节 MIT 增益 */
    uint8_t wheel_enable;  /* 1: 使用平衡环轮力矩; 0: 轮力矩清零 */
    uint8_t sync;          /* 1: 本拍四个关节同拍发送 */
    uint8_t done;          /* 1: 跳跃结束，本拍起恢复正常平衡输出 */
} jump_cmd_t;

extern float jump_tau;     /* 蹬伸起始力矩 (N·m)，UART8 "JTQ=" 可改；低于 JUMP_TAU_MIN 不跳，高于 JUMP_TAU_MAX 按上限 */

void jump_ctrl_reset(void);
void jump_ctrl_start(uint32_t now_ms);
JumpPhase_e  jump_ctrl_phase(void);
JumpResult_e jump_ctrl_result(void);   /* 最近一次跳跃的结束原因 */

/* 每个控制拍调用一次。l_L/l_R 为正运动学腿长；upright_ok 表示机体姿态满足蹬伸条件；
 * hold_kp/hold_kd 为下蹲阶段使用的常规腿部增益。 */
void jump_ctrl_step(uint32_t now_ms, float l_L, float l_R, uint8_t upright_ok,
                    float hold_kp, float hold_kd, jump_cmd_t *cmd);

#endif
