# 验证记录 — 2026-10-23

以下针对完整源码新IMU版。未连接机器人、刷写或操作电机；本地编译产物不分发。

| 检查 | 实际结果 | 边界 |
| --- | --- | --- |
| 原始归档 | 5673文件、598231595字节，原始完整备份有逐文件SHA-256；迁移前候选另有385文件/81469792字节快照 | 两阶段均只在公共目录外；不将候选称为原硬件调通版本 |
| Keil全量重建 | MDK Plus5.34、ARMCC5.06u7 build960；38个C文件+startup汇编+链接，0错误/0警告 | 无硬件验证；实际CMSIS6.3/CORE6.2、DFP2.15 |
| 链接大小 | Code32360、RO652、RW184、ZI3712字节 | 非运行内存峰值测量 |
| ARM GCC | GCC13.3.0，38个C目标，0失败/0警告 | 不执行ARMCC启动汇编或GCC链接 |
| IMU栈主机测试 | 真实新后端、LibDriver子集与Mahony配寄存器总线mock：配置、300样本校准、AUX ID/NACK/有界超时、缺磁、单位/符号、已知倾角、tick回绕、已知旋转、归一化通过 | 合成数据，非真实传感器录制；不验证SPI/AUX物理时序 |
| HAL端口测试 | 真实imu_port配mock HAL，检查SPI读写位、片选收尾与失败传播 | 不连接SPI设备 |
| 原STOP/比例 | 实际robot_logic_update的STOP、退出STOP、状态和目标缩放测试 | 不证明原RF209S拨杆正确解析；未测试电机实物 |
| 电机协议编码 | 真实DM/JC/bsp_can配mock HAL，FD/FC、A0/A2动作值1、入队失败传播 | 不发送CAN，入队不等于ACK |
| 离线帧工具 | 6项固定字节SBUS/DBUS假设解码测试通过 | 人工向量，不证明实际协议/端口模式 |
| 正常PID保持 | 默认增益、balance控制计算、电机ID/方向和消费者单位保持；新后端数值差异另列 | 不保证旧/新固件等价 |
| 模型与ST文件 | 11模型与原件SHA-256一致；284个ST库文件与本机CubeF4 1.28.3一致 | CAD未成功打开/重建/导出；新电脑pack解析未复现 |

## DM-H3510 轮毂驱动 — 2026-12-23

没有接电机、没有刷写。检查内容与结果：

| 检查 | 结果 |
| --- | --- |
| `python3 tools/run_host_tests.py` | 通过。新增 `h3510`（帧编码、限幅、非有限输入、反馈换算、饱和标志、方向、寄存器探测各分支）、`wheel_jc` / `wheel_h3510`（选择层；JC 分支逐字节核对与原 `main.c` 相同的帧）、`odometry_jc` / `odometry_h3510`（里程回绕与符号） |
| 变异检查 | 19 处故意改错中 18 处被断言发现；剩下 1 处与原逻辑等价，另补了针对性的断言 |
| `tools/check_firmware.py`，默认与 `-DWHEEL_MOTOR_TYPE=1` 各一次 | 41 个编译单元，0 失败，0 警告。编译器是 Apple clang 的 arm-none-eabi 目标，只编译不链接 |
| Keil 编译链接 | 未做；`Imu.uvprojx` 手工加入了 `dm_h3510.c`、`wheel_motor.c` |

测试里的"电机"是按说明书帧格式写的模拟，不能证明真实电机的行为。待实物核实的项目见 hardware.md 的 DM-H3510 一节。

## 跳跃状态 — 2026-12-23

未连接机器人、未刷写、未操作电机；Keil 与 ARM GCC 均未重新运行。

| 检查 | 实际结果 | 边界 |
| --- | --- | --- |
| 跳跃状态机 | 真实 jump_ctrl 配合成腿长：完整四阶段、tick 回绕、下蹲三类门限、蹬伸/腾空超时、力矩上下限、异常腿长通过 | 无动力学；不证明能离地或落地稳定 |
| 平衡控制集成 | 真实 balance_ctrl + jump_ctrl + leg_kinematics：各阶段关节目标、增益、轮力矩开关、交回 BALANCE；全程关节力矩前馈为 0 | 合成反馈，不经过 CAN |
| 遥控触发 | 真实 robot_logic_update：回中解锁、60 ms 保持、单帧尖峰、行驶/转向/滚动/力矩为 0 时拒绝、STOP 优先 | 不证明 RF209S 的 CH3 解析 |
| 电机协议 | 新增带返回值的 MIT/轮力矩发送与原帧逐字节一致，入队失败原样返回 | mock CAN |
| 变异检查 | 人为改坏 8 处（轮力矩开关、力矩上限、刚度取腿、腾空最短时间、触发保持时间、触发后回中、集成层轮力矩开关、重复进入时重启状态机），全部被断言拦截 | 手工抽查，非覆盖率 |
| 仅编译检查 | `tools/check_firmware.py` 以 Apple clang 21 的 arm-none-eabi 目标代替 ARM GCC：39 个 C 文件，0 失败/0 警告 | 不是 ARM GCC，也不是 Keil ARMCC5；未链接。`Imu.uvprojx` 已手工加入 `jump_ctrl.c`，未在 Keil 中打开验证 |

运行 `python tools/run_host_tests.py` 重现主机测试，`python tools/check_firmware.py` 重现附加ARM C编译；Keil见[build.md](build.md)。云端CI使用运行器预装的GCC/Python执行主机离线测试，不安装额外工具链；ARM GCC与Keil链接是上述实际本机检查，CI不能替代这些检查或硬件试验。
