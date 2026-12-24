/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef __WHEEL_MOTOR_H__
#define __WHEEL_MOTOR_H__

#include "jc_motor.h"   /* MOTOR_L_WHEEL / MOTOR_R_WHEEL, g_motor_fb */
#include "dm_h3510.h"

/*
 * 轮毂电机选择。默认保持原样机的 JC 轮毂；改用达妙 DM-H3510 时，
 * 把下面的默认值改成 WHEEL_MOTOR_DM_H3510，或在 Keil 工程的 C/C++ Define 里加
 * WHEEL_MOTOR_TYPE=1。两种驱动的反馈都写入 g_motor_fb[5/6] (位置 deg、速度 rpm)。
 */
#define WHEEL_MOTOR_JC        0
#define WHEEL_MOTOR_DM_H3510  1
#ifndef WHEEL_MOTOR_TYPE
#define WHEEL_MOTOR_TYPE WHEEL_MOTOR_JC
#endif

/* 使能前的准备。返回 1 表示可以使能电机；返回 0 表示轮毂电机明确报告了错误配置
 * (H3510 不在 MIT 模式或量程异常)，调用方不应使能任何电机。JC 恒返回 1。 */
uint8_t wheel_motor_prepare(void);
/* 最近一次 prepare 的探测结果 (dm_h3510_probe_t)；JC 恒为 0。 */
uint8_t wheel_motor_probe_status(uint8_t id);

/* 运行中的轮毂故障标志，0 表示正常。bit0-3 左轮故障码、bit4-7 右轮故障码
 * (达妙 ERR：8 过压, 9 欠压, A 过流, B MOS 过温, C 线圈过温, D 通讯丢失, E 过载)，
 * bit8 / bit9 左 / 右轮位置反馈饱和。JC 恒为 0。 */
uint16_t wheel_motor_fault_flags(void);

void wheel_motor_enable_all(void);
void wheel_motor_disable(uint8_t id);
void wheel_motor_set_torque(uint8_t id, float torque_nm);
HAL_StatusTypeDef wheel_motor_set_torque_checked(uint8_t id, float torque_nm);

/* 右轮位置在里程累计中的符号。主循环对右轮速度取负 (两轮镜像安装)：
 * DM-H3510 的位置和速度出自同一帧、符号一致，所以位置同样取负；
 * JC 保持原代码的直接相加 (该符号未按实物核实，见 docs/known-issues.md)。 */
#if WHEEL_MOTOR_TYPE == WHEEL_MOTOR_DM_H3510
#define WHEEL_ODOM_SIGN_R  (-1.0f)
#else
#define WHEEL_ODOM_SIGN_R  (1.0f)
#endif

/* 位置反馈回绕参数 (deg)：总量程与判定回绕的跳变门限。JC 保持原常数。 */
static inline void wheel_motor_pos_wrap(uint8_t id, float *full_range, float *wrap_thresh)
{
#if WHEEL_MOTOR_TYPE == WHEEL_MOTOR_DM_H3510
    *full_range  = dm_h3510_pos_range_deg(id);
    *wrap_thresh = 0.5f * (*full_range);
#else
    (void)id;
    *full_range  = 167772.0f;  /* JC position: 24-bit signed, ±83886° */
    *wrap_thresh = 80000.0f;
#endif
}

#endif /* __WHEEL_MOTOR_H__ */
