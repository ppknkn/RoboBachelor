/* SPDX-License-Identifier: GPL-3.0-only */
/* Wheel motor selection layer, compiled once per WHEEL_MOTOR_TYPE; records the frames it enqueues. */
#include "wheel_motor.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

CAN_HandleTypeDef hcan1;
static uint32_t tick;
uint32_t HAL_GetTick(void) { return tick++; }
void HAL_Delay(uint32_t ms) { tick += ms; }
HAL_StatusTypeDef HAL_CAN_ConfigFilter(CAN_HandleTypeDef *c, CAN_FilterTypeDef *f) { (void)c; (void)f; return HAL_OK; }
HAL_StatusTypeDef HAL_CAN_Start(CAN_HandleTypeDef *c) { (void)c; return HAL_OK; }
HAL_StatusTypeDef HAL_CAN_ActivateNotification(CAN_HandleTypeDef *c, uint32_t n) { (void)c; (void)n; return HAL_OK; }

#define LOG_MAX 64
static struct { uint32_t id; uint8_t data[8]; } log_[LOG_MAX];
static unsigned log_n;
static uint32_t mode_reply = 1U;
static uint8_t motor_present;

HAL_StatusTypeDef HAL_CAN_AddTxMessage(CAN_HandleTypeDef *can, CAN_TxHeaderTypeDef *header,
                                     uint8_t *data, uint32_t *mailbox)
{
    assert(can == &hcan1 && log_n < LOG_MAX);
    log_[log_n].id = header->StdId;
    memcpy(log_[log_n].data, data, 8);
    ++log_n;
    *mailbox = 0U;
#if WHEEL_MOTOR_TYPE == WHEEL_MOTOR_DM_H3510
    if (header->StdId == 0x7FFU && motor_present) {
        const float ranges[3] = {12.5f, 280.0f, 1.0f};
        uint8_t reply[8] = { data[0], 0, 0x33, data[3], 0, 0, 0, 0 };
        uint32_t v = mode_reply;
        if (data[3] >= 21) memcpy(&v, &ranges[data[3] - 21], 4);
        reply[4] = (uint8_t)v; reply[5] = (uint8_t)(v >> 8); reply[6] = (uint8_t)(v >> 16); reply[7] = (uint8_t)(v >> 24);
        dm_h3510_parse_rx(reply);
    }
#endif
    return HAL_OK;
}

int main(void)
{
    float range, thresh;
#if WHEEL_MOTOR_TYPE == WHEEL_MOTOR_DM_H3510
    /* Healthy motors: four register reads each, then both may be enabled. */
    motor_present = 1; mode_reply = 1U;
    assert(wheel_motor_prepare() == 1 && log_n == 8);
    for (unsigned i = 0; i < 8; ++i) assert(log_[i].id == 0x7FFU && log_[i].data[0] == (i < 4 ? 5 : 6));
    assert(wheel_motor_probe_status(MOTOR_L_WHEEL) == DM_H3510_PROBE_OK);
    assert(wheel_motor_probe_status(MOTOR_R_WHEEL) == DM_H3510_PROBE_OK);
    log_n = 0; wheel_motor_enable_all();
    assert(log_n == 2 && log_[0].id == 5 && log_[1].id == 6 && log_[0].data[7] == 0xFC && log_[1].data[7] == 0xFC);
    log_n = 0; wheel_motor_set_torque(MOTOR_R_WHEEL, 0.25f);
    assert(log_n == 1 && log_[0].id == 6 && (((log_[0].data[6] & 0x0F) << 8) | log_[0].data[7]) == 2559);
    assert(wheel_motor_set_torque_checked(MOTOR_L_WHEEL, 0.0f) == HAL_OK && log_[1].id == 5);
    log_n = 0; wheel_motor_disable(MOTOR_L_WHEEL);
    assert(log_n == 1 && log_[0].id == 5 && log_[0].data[7] == 0xFD);
    wheel_motor_pos_wrap(MOTOR_L_WHEEL, &range, &thresh);
    assert(range > 1432.3f && range < 1432.5f && thresh == 0.5f * range);

    /* Fault flags: enabled (1) and disabled (0) are not faults; codes >= 8 and saturation are. */
    assert(wheel_motor_fault_flags() == 0);
    const uint8_t on[8] = {0x15, 0x7F,0xFF, 0x7F,0xF7,0xFF, 30, 30};
    dm_h3510_parse_rx(on);
    assert(wheel_motor_fault_flags() == 0);
    const uint8_t right_overtemp[8] = {0xC6, 0x7F,0xFF, 0x7F,0xF7,0xFF, 30, 120};
    dm_h3510_parse_rx(right_overtemp);
    assert(wheel_motor_fault_flags() == 0x0C0);
    const uint8_t left_undervolt[8] = {0x95, 0x7F,0xFF, 0x7F,0xF7,0xFF, 30, 30};
    dm_h3510_parse_rx(left_undervolt);
    assert(wheel_motor_fault_flags() == 0x0C9);
    dm_h3510_fb[1].pos_saturated = 1;
    assert(wheel_motor_fault_flags() == 0x2C9);

    /* No reply: keep going on default ranges. Wrong mode: refuse to enable anything. */
    motor_present = 0; log_n = 0;
    assert(wheel_motor_prepare() == 1);
    assert(wheel_motor_probe_status(MOTOR_L_WHEEL) == DM_H3510_PROBE_NO_REPLY);
    motor_present = 1; mode_reply = 3U; log_n = 0;
    assert(wheel_motor_prepare() == 0);
    assert(wheel_motor_probe_status(MOTOR_R_WHEEL) == DM_H3510_PROBE_NOT_MIT);
    puts("wheel motor (DM-H3510): probe policy, enable, torque, disable and wrap range passed (mock CAN only)");
#else
    /* JC path must enqueue exactly what main.c used to send. */
    const uint8_t mode[8]   = {0x2B,0,0x60,0,0,0,0,0};
    const uint8_t enable[8] = {0x2B,0,0xA2,0,0,1,0,0};
    const uint8_t torque[8] = {0x2B,0,0x20,0,0,25,0,0};
    const uint8_t idle[8]   = {0x2B,0,0xA0,0,0,1,0,0};
    (void)mode_reply; (void)motor_present;
    assert(wheel_motor_prepare() == 1 && log_n == 0 && wheel_motor_probe_status(MOTOR_L_WHEEL) == 0);
    assert(wheel_motor_fault_flags() == 0);
    wheel_motor_enable_all();
    assert(log_n == 4);
    assert(log_[0].id == 0x605U && memcmp(log_[0].data, mode, 8) == 0);
    assert(log_[1].id == 0x605U && memcmp(log_[1].data, enable, 8) == 0);
    assert(log_[2].id == 0x606U && memcmp(log_[2].data, mode, 8) == 0);
    assert(log_[3].id == 0x606U && memcmp(log_[3].data, enable, 8) == 0);
    log_n = 0; wheel_motor_set_torque(MOTOR_L_WHEEL, 0.25f);
    assert(log_n == 1 && log_[0].id == 0x605U && memcmp(log_[0].data, torque, 8) == 0);
    assert(wheel_motor_set_torque_checked(MOTOR_R_WHEEL, 0.25f) == HAL_OK && log_[1].id == 0x606U);
    log_n = 0; wheel_motor_disable(MOTOR_R_WHEEL);
    assert(log_n == 1 && log_[0].id == 0x606U && memcmp(log_[0].data, idle, 8) == 0);
    wheel_motor_pos_wrap(MOTOR_L_WHEEL, &range, &thresh);
    assert(range == 167772.0f && thresh == 80000.0f);
    puts("wheel motor (JC): unchanged mode/enable/torque/idle frames and wrap constants passed (mock CAN only)");
#endif
    return 0;
}
