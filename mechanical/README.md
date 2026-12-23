[项目首页](../README.md) · **机械模型**　|　**简体中文** · [English](README.en.md)

# RoboBachelor 机械模型

原样机采用**中心对称**布局，两侧髋电机前后错开。**镜像对称**版保留单侧腿的连杆与传动几何，以车架纵向中面为基准镜像另一侧，并将底板的 8 个安装槽成对布置。

<p align="center">
  <img src="../media/leg-mechanism.png" width="760" alt="单侧轮腿的 CAD 视图、连杆几何和关键尺寸。"><br>
  <em>单侧轮腿的传动结构与几何关系</em>
</p>

## 装配模型

完整下载 `mechanical/` 目录，保留各方案内的文件名和相对路径。在 SolidWorks 中打开对应的总装（`.SLDASM`），再从装配树进入零件（`.SLDPRT`）。

| 方案 | 总装入口 | 装配与引用文件 |
| --- | --- | --- |
| [镜像对称](native/mirror-symmetry/) | [RoboBachelor-mirror.SLDASM](native/mirror-symmetry/RoboBachelor-mirror.SLDASM) | 3 个装配，15 个零件 |
| [中心对称](native/central-symmetry/) | [!总装_tiny.SLDASM](native/central-symmetry/!总装_tiny.SLDASM) | 2 个装配，9 个零件 |

用 **SolidWorks 2026** 打开镜像版总装，通过顶层镜像特征查看两腿同步运动。编辑前先核对文档单位，另存方案时在 SolidWorks 内管理装配引用。

<details>
<summary>按部件对照两版装配与零件</summary>

| 部件 | 镜像对称 | 中心对称 |
| --- | --- | --- |
| 腿部装配 | [基准侧](native/mirror-symmetry/串联右腿260406-tiny.SLDASM) · [镜像侧](native/mirror-symmetry/opposite-串联右腿260406-tiny.SLDASM) | [打开](native/central-symmetry/串联右腿260406-tiny.SLDASM) |
| 车架 | [打开](native/mirror-symmetry/车架260412_tiny.SLDPRT) | [打开](native/central-symmetry/车架260412_tiny.SLDPRT) |
| 串联腿 | [基准侧](native/mirror-symmetry/串联腿_260406-tiny.SLDPRT) · [镜像侧](native/mirror-symmetry/opposite-串联腿_260406-tiny.SLDPRT) | [打开](native/central-symmetry/串联腿_260406-tiny.SLDPRT) |
| 电机架 | [基准侧](native/mirror-symmetry/电机架260412_tiny.SLDPRT) · [镜像侧 1](native/mirror-symmetry/opposite-电机架260412_tiny.SLDPRT) · [镜像侧 2](native/mirror-symmetry/opposite-电机架260412_tiny1.SLDPRT) | [打开](native/central-symmetry/电机架260412_tiny.SLDPRT) |
| 主动齿轮 | [基准侧](native/mirror-symmetry/主动齿轮_tiny.SLDPRT) · [镜像侧](native/mirror-symmetry/opposite-主动齿轮_tiny.SLDPRT) | [打开](native/central-symmetry/主动齿轮_tiny.SLDPRT) |
| 车轮 | [基准侧](native/mirror-symmetry/轮.SLDPRT) · [镜像侧](native/mirror-symmetry/opposite-轮.SLDPRT) | [打开](native/central-symmetry/轮.SLDPRT) |
| DM 电机 | [打开](native/mirror-symmetry/DM-J4310-2EC-V1.1_3d_20260228_1.SLDPRT) | [打开](native/central-symmetry/DM-J4310-2EC-V1.1_3d_20260228_1.SLDPRT) |
| JC 电机 | [基准侧](native/mirror-symmetry/JC4310尺寸.SLDPRT) · [镜像侧](native/mirror-symmetry/opposite-jc4310尺寸.SLDPRT) | [打开](native/central-symmetry/JC4310尺寸.SLDPRT) |
| rline1050 | [打开](native/mirror-symmetry/rline1050.SLDPRT) | [打开](native/central-symmetry/rline1050.SLDPRT) |
| RoboMaster A 板 | [打开](native/mirror-symmetry/Robomaster_A_board.SLDPRT) | [打开](native/central-symmetry/Robomaster_A_board.SLDPRT) |

</details>

## 3D 打印

镜像版提供 11 种零件的 [SolidWorks 源文件](native/mirror-symmetry/3d%20print/parts/)和 [STEP 文件](native/mirror-symmetry/3d%20print/)。修改尺寸时使用源文件，准备切片时按 STEP 文件名核对数量。

打印前请核对单位、材料、配合公差和左右件方向。具体要求见[制造资料说明](../docs/mechanical-notes.md#检查与制造资料)。

## 镜像版验证

- **轮心对齐**　轮距为 290.3 mm，每侧前后髋电机轴距为 78.5 mm。在总装保存姿态和另外 4 个采样姿态下，左右轮心的前后位置和高度均一致。
- **局部干涉**　保存姿态下，车架与新安装位置未检出实体重叠。齿轮齿面、电机与连杆、电机与支架之间仍有局部重叠，需要复核。
- **待验证项**　腿部全行程、齿轮啮合和实物跳跃尚未验证。使用现有 PID 固件前，还需核对电机方向与关节零位。

[完整检查记录](../docs/mechanical-notes.md#镜像对称方案) · [文件大小与 SHA-256 清单](native-manifest.json) · [许可与第三方署名](../LICENSE.md)
