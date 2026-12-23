**Project** · [Mechanical models](mechanical/README.en.md)　|　[简体中文](README.md) · **English**

# RoboBachelor

RoboBachelor (formerly **SparkR**) is a compact two-wheeled legged robot built around an STM32. Its hub motors drive and balance the robot, while a similar-linkage mechanism on each side adjusts leg length and angle.

<p align="center">
  <img src="media/robobachelor-prototype.webp" width="540" alt="Side gears, linkages, hub motors and electronics on the centrally symmetric prototype."><br>
  <em>RoboBachelor’s original centrally symmetric prototype</em>
</p>

## Wheel legs

Two hip motors on each side of the chassis drive gears and links that position the wheel relative to the body. The firmware uses inverse kinematics to convert the desired leg length and angle into two joint angles per leg.

The `mirror-symmetry` branch preserves the prototype’s **centrally symmetric** layout and adds a **mirror-symmetric** design. The new layout mirrors the hip motors, gears and links across the chassis’s longitudinal center plane. Wheel alignment has been checked in CAD. Physical jump tests are still pending.

[Assemblies and parts](mechanical/README.en.md#assemblies) · [3D printing](mechanical/README.en.md#3d-printing) · [CAD checks](mechanical/README.en.md#mirror-symmetry-checks)

## Motion demo

<p align="center">
  <img src="media/indoor-motion.webp" width="31%" alt="The original prototype driving indoors.">
  <a href="https://github.com/ppknkn/RoboBachelor/raw/refs/heads/main/media/robobachelor-motion.mp4"><img src="media/robobachelor-motion.gif" width="27%" alt="The original prototype moving and turning. Click to download the full video."></a>
  <img src="media/outdoor-motion.webp" width="31%" alt="The original prototype driving on a wooden deck."><br>
  <em>Indoor and outdoor tests of the centrally symmetric prototype</em> · <a href="https://github.com/ppknkn/RoboBachelor/raw/refs/heads/main/media/robobachelor-motion.mp4">Full video (26 s, silent MP4)</a>
</p>

## Hardware and control

The firmware handles stand-up, balancing, forward and reverse motion, steering and leg length. When the speed stick returns to center, the position loop helps the robot hold its position.

| Module | Configuration |
| --- | --- |
| Controller | STM32F427IIHx, Keil target `Imu` |
| State estimation | MPU6500, IST8310, joint and wheel feedback |
| Motors | Four DM4310 joint drives and two JC hub drives on CAN1 |
| Input and tuning | Speed, steering and leg length commands, STOP switch and UART8 tuning |

```mermaid
flowchart LR
    RC[Remote input] --> TARGET[Speed / turning<br/>Leg length]
    IMU[IMU] --> EST[Attitude /<br/>state estimate]
    FB[Motor feedback] --> EST
    TARGET --> PID[Position PI<br/>Speed P<br/>Pitch PD / Yaw P]
    EST --> PID
    TARGET --> IK[Leg inverse<br/>kinematics]
    PID --> WHEEL[CAN<br/>Wheel torques]
    IK --> LEG[CAN<br/>4 joint targets]
```

[Hardware and wiring](docs/hardware.md) · [PID gains and kinematics](docs/control.md) · [Control source](firmware/Src/control/)

## Quick start

```bash
git clone --branch mirror-symmetry https://github.com/ppknkn/RoboBachelor.git
cd RoboBachelor
python tools/run_host_tests.py
```

For CAD, keep the entire `mechanical/` directory together and follow the [mechanical guide](mechanical/README.en.md). For firmware, open `firmware/MDK-ARM/Imu.uvprojx` in Keil, select `Imu` and run Rebuild. The [build guide](docs/build.md) covers toolchain setup and ARM GCC checks.

> **Physically disconnect motor power before flashing or checking the firmware.** Startup requests motor enable. The new IMU backend still needs hardware validation, and RF209S HOLD does not guarantee a stop on signal loss. Follow the [bring-up guide](docs/bring-up.md). On mirrored hardware, also check motor directions and joint zero positions.

The engineering notes are in Chinese. See [firmware validation](docs/validation.md), [IMU backend](docs/imu-backend.md), [STOP behavior and software limits](docs/safety.md) and [known issues](docs/known-issues.md).

## License and credits

The leg layout draws on the [serial-leg infantry robot design](https://bbs.robomaster.com/article/803691) shared by Shanghai Jiao Tong University’s Jiaolong team. Thanks to the team for publishing its work.

[License and attribution](LICENSE.md) · [Photos and video](media/README.en.md) · [Contributing](CONTRIBUTING.md)
