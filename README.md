**项目首页** · [机械模型](mechanical/README.md)　|　**简体中文** · [English](README.en.md)

# RoboBachelor

RoboBachelor（原名 **SparkR**）是一台基于 STM32 的小型两轮腿机器人。轮毂电机负责行驶和保持平衡，机身两侧的相似连杆机构调节腿长和腿角。

<p align="center">
  <img src="media/robobachelor-prototype.webp" width="540" alt="中心对称样机的侧面齿轮、连杆、轮毂电机和机身板卡。"><br>
  <em>RoboBachelor 中心对称样机</em>
</p>

## 轮腿机构

每条腿由两台髋电机驱动。电机集中在机身侧面，通过齿轮和连杆改变轮心相对机身的位置。固件根据目标腿长和腿角，用逆运动学求出两个关节的目标角度。

`mirror-symmetry` 分支保留了原样机的**中心对称**布局，并新增**镜像对称**方案。新版将两侧髋电机、齿轮和连杆沿车架纵向中面对称布置，已在 CAD 中检查轮心对齐情况，尚未验证实物跳跃。

[两版总装与零件](mechanical/README.md#装配模型) · [镜像版 3D 打印](mechanical/README.md#3d-打印) · [CAD 验证记录](mechanical/README.md#镜像版验证)

## 运动演示

<p align="center">
  <img src="media/indoor-motion.webp" width="31%" alt="中心对称样机在室内地面行驶。">
  <a href="https://github.com/ppknkn/RoboBachelor/raw/refs/heads/main/media/robobachelor-motion.mp4"><img src="media/robobachelor-motion.gif" width="27%" alt="中心对称样机移动和转向的动图，点击下载完整视频。"></a>
  <img src="media/outdoor-motion.webp" width="31%" alt="中心对称样机在室外木质地面行驶。"><br>
  <em>中心对称样机的室内与室外测试</em> · <a href="https://github.com/ppknkn/RoboBachelor/raw/refs/heads/main/media/robobachelor-motion.mp4">下载完整视频（26 秒，无声 MP4）</a>
</p>

## 硬件与控制

固件支持起身、平衡、前后行驶、转向和腿长调节。速度摇杆回中时，位置环参与控制，帮助机器人保持原位。

| 模块 | 工程配置 |
| --- | --- |
| 主控 | STM32F427IIHx，Keil 工程目标为 `Imu` |
| 状态估计 | MPU6500、IST8310 及关节和车轮反馈 |
| 电机 | CAN1 连接 4 个 DM4310 关节驱动和 2 个 JC 轮毂驱动 |
| 遥控与调试 | 速度、转向和腿长指令，STOP 拨杆，UART8 参数调试 |

```mermaid
flowchart LR
    RC[遥控输入] --> TARGET[速度 / 转向<br/>腿长目标]
    IMU[IMU] --> EST[姿态与状态估计]
    FB[电机反馈] --> EST
    TARGET --> PID[位置 PI → 速度 P<br/>直立 PD<br/>偏航角速度 P]
    EST --> PID
    TARGET --> IK[腿部逆运动学]
    PID --> WHEEL[CAN<br/>左右轮力矩]
    IK --> LEG[CAN<br/>四个关节目标]
```

[硬件与接线](docs/hardware.md) · [PID 参数与运动学](docs/control.md) · [控制源码](firmware/Src/control/)

## 快速开始

```bash
git clone --branch mirror-symmetry https://github.com/ppknkn/RoboBachelor.git
cd RoboBachelor
python tools/run_host_tests.py
```

查看模型时，保留完整的 `mechanical/` 目录，按[机械模型指南](mechanical/README.md)打开总装。编译固件时，用 Keil 打开 `firmware/MDK-ARM/Imu.uvprojx`，选择 `Imu` 目标并执行 Rebuild。工具链配置和 ARM GCC 检查见[构建说明](docs/build.md)。

> **下载或检查固件前，请先物理断开电机动力电源。** 固件启动时会请求使能电机。新 IMU 后端尚未通过真机验证，RF209S 的 HOLD 无法保证失联停机。请按[上电步骤](docs/bring-up.md)逐项检查，镜像版还需核对电机方向和关节零位。

[固件验证](docs/validation.md) · [IMU 后端](docs/imu-backend.md) · [STOP 与软件边界](docs/safety.md) · [已知问题](docs/known-issues.md)

## 许可与致谢

腿部构型参考了上海交通大学交龙战队的[串联腿步兵机器人机械结构开源资料](https://bbs.robomaster.com/article/803691)。感谢交龙战队分享设计。

[许可与第三方署名](LICENSE.md) · [实物照片与视频](media/README.md) · [贡献指南](CONTRIBUTING.md)
