/* SPDX-License-Identifier: GPL-3.0-only */
#include "wheel_motor.h"

#if (DM_H3510_ID_L != MOTOR_L_WHEEL) || (DM_H3510_ID_R != MOTOR_R_WHEEL)
#error "DM-H3510 CAN IDs must match MOTOR_L_WHEEL / MOTOR_R_WHEEL"
#endif

#if WHEEL_MOTOR_TYPE == WHEEL_MOTOR_DM_H3510

static uint8_t probe_status[DM_H3510_COUNT];

uint8_t wheel_motor_prepare(void)
{
    uint8_t ok = 1;
    dm_h3510_init();
    for (uint8_t id = MOTOR_L_WHEEL; id <= MOTOR_R_WHEEL; ++id) {
        dm_h3510_probe_t r = dm_h3510_probe(id);
        probe_status[id - MOTOR_L_WHEEL] = (uint8_t)r;
        /* 没有回复时沿用默认量程继续；电机明确回答了错误配置则拒绝使能。 */
        if (r == DM_H3510_PROBE_NOT_MIT || r == DM_H3510_PROBE_BAD_RANGE) ok = 0;
    }
    return ok;
}

uint8_t wheel_motor_probe_status(uint8_t id)
{
    return (id >= MOTOR_L_WHEEL && id <= MOTOR_R_WHEEL) ? probe_status[id - MOTOR_L_WHEEL] : 0U;
}

uint16_t wheel_motor_fault_flags(void)
{
    uint16_t flags = 0;
    for (unsigned i = 0; i < DM_H3510_COUNT; ++i) {
        uint8_t err = dm_h3510_fb[i].err;      /* 0 失能、1 使能不是故障 */
        if (err >= 8U) flags |= (uint16_t)(err << (4U * i));
        if (dm_h3510_fb[i].pos_saturated) flags |= (uint16_t)(0x100U << i);
    }
    return flags;
}

void wheel_motor_enable_all(void)
{
    (void)dm_h3510_set_enabled_checked(MOTOR_L_WHEEL, 1);
    HAL_Delay(5);
    (void)dm_h3510_set_enabled_checked(MOTOR_R_WHEEL, 1);
    HAL_Delay(5);
}

void wheel_motor_disable(uint8_t id)
{
    (void)dm_h3510_set_enabled_checked(id, 0);
}

HAL_StatusTypeDef wheel_motor_set_torque_checked(uint8_t id, float torque_nm)
{
    return dm_h3510_set_torque_checked(id, torque_nm);
}

#else /* WHEEL_MOTOR_JC：与原 main.c 相同的帧和延时 */

uint8_t wheel_motor_prepare(void) { return 1; }
uint8_t wheel_motor_probe_status(uint8_t id) { (void)id; return 0; }
uint16_t wheel_motor_fault_flags(void) { return 0; }

void wheel_motor_enable_all(void)
{
    jc_motor_set_mode(MOTOR_L_WHEEL, MODE_TORQUE);
    HAL_Delay(5);
    jc_motor_enable(MOTOR_L_WHEEL);
    HAL_Delay(5);
    jc_motor_set_mode(MOTOR_R_WHEEL, MODE_TORQUE);
    HAL_Delay(5);
    jc_motor_enable(MOTOR_R_WHEEL);
    HAL_Delay(5);
}

void wheel_motor_disable(uint8_t id)
{
    jc_motor_disable(id);
}

HAL_StatusTypeDef wheel_motor_set_torque_checked(uint8_t id, float torque_nm)
{
    return jc_motor_set_torque_checked(id, torque_nm);
}

#endif

void wheel_motor_set_torque(uint8_t id, float torque_nm)
{
    (void)wheel_motor_set_torque_checked(id, torque_nm);
}
