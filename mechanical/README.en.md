[Project](../README.en.md) · **Mechanical models**　|　[简体中文](README.md) · **English**

# RoboBachelor mechanical models

The **centrally symmetric** prototype staggers the hip motors on opposite sides of the chassis. The **mirror-symmetric** design keeps the linkage and transmission geometry of one leg and mirrors it across the longitudinal center plane. The base plate has eight mounting slots in matching pairs.

<p align="center">
  <img src="../media/leg-mechanism.png" width="760" alt="CAD view, linkage geometry and key dimensions of one wheel leg."><br>
  <em>Transmission and linkage geometry of a single wheel leg</em>
</p>

## Assemblies

Download the entire `mechanical/` directory and keep the filenames and relative paths intact. Open the top-level assembly (`.SLDASM`) in SolidWorks, then select a part (`.SLDPRT`) in the assembly tree.

| Design | Top-level assembly | CAD files |
| --- | --- | --- |
| [Mirror symmetry](native/mirror-symmetry/) | [RoboBachelor-mirror.SLDASM](native/mirror-symmetry/RoboBachelor-mirror.SLDASM) | 3 assemblies, 15 parts |
| [Central symmetry](native/central-symmetry/) | [!总装_tiny.SLDASM](native/central-symmetry/!总装_tiny.SLDASM) | 2 assemblies, 9 parts |

Open the mirrored assembly in **SolidWorks 2026** and use the top-level mirror feature to inspect synchronized leg motion. Check document units before editing and manage references within SolidWorks when saving a copy.

<details>
<summary>Compare subassemblies and parts by component</summary>

| Component | Mirror symmetry | Central symmetry |
| --- | --- | --- |
| Leg assembly | [Reference](native/mirror-symmetry/串联右腿260406-tiny.SLDASM) · [Mirror](native/mirror-symmetry/opposite-串联右腿260406-tiny.SLDASM) | [Open](native/central-symmetry/串联右腿260406-tiny.SLDASM) |
| Chassis | [Open](native/mirror-symmetry/车架260412_tiny.SLDPRT) | [Open](native/central-symmetry/车架260412_tiny.SLDPRT) |
| Leg linkage | [Reference](native/mirror-symmetry/串联腿_260406-tiny.SLDPRT) · [Mirror](native/mirror-symmetry/opposite-串联腿_260406-tiny.SLDPRT) | [Open](native/central-symmetry/串联腿_260406-tiny.SLDPRT) |
| Motor mount | [Reference](native/mirror-symmetry/电机架260412_tiny.SLDPRT) · [Mirror 1](native/mirror-symmetry/opposite-电机架260412_tiny.SLDPRT) · [Mirror 2](native/mirror-symmetry/opposite-电机架260412_tiny1.SLDPRT) | [Open](native/central-symmetry/电机架260412_tiny.SLDPRT) |
| Drive gear | [Reference](native/mirror-symmetry/主动齿轮_tiny.SLDPRT) · [Mirror](native/mirror-symmetry/opposite-主动齿轮_tiny.SLDPRT) | [Open](native/central-symmetry/主动齿轮_tiny.SLDPRT) |
| Wheel | [Reference](native/mirror-symmetry/轮.SLDPRT) · [Mirror](native/mirror-symmetry/opposite-轮.SLDPRT) | [Open](native/central-symmetry/轮.SLDPRT) |
| DM motor | [Open](native/mirror-symmetry/DM-J4310-2EC-V1.1_3d_20260228_1.SLDPRT) | [Open](native/central-symmetry/DM-J4310-2EC-V1.1_3d_20260228_1.SLDPRT) |
| JC motor | [Reference](native/mirror-symmetry/JC4310尺寸.SLDPRT) · [Mirror](native/mirror-symmetry/opposite-jc4310尺寸.SLDPRT) | [Open](native/central-symmetry/JC4310尺寸.SLDPRT) |
| rline1050 | [Open](native/mirror-symmetry/rline1050.SLDPRT) | [Open](native/central-symmetry/rline1050.SLDPRT) |
| RoboMaster A board | [Open](native/mirror-symmetry/Robomaster_A_board.SLDPRT) | [Open](native/central-symmetry/Robomaster_A_board.SLDPRT) |

</details>

## 3D printing

All 11 parts in the mirrored design’s print folder are available as [SolidWorks source files](native/mirror-symmetry/3d%20print/parts/) and [STEP exports](native/mirror-symmetry/3d%20print/). Edit dimensions in the source files and check the quantities in the STEP filenames before slicing.

Check units, materials, fit tolerances and handedness before printing. See the [manufacturing notes](../docs/mechanical-notes.md#检查与制造资料) for details.

## Mirror symmetry checks

- **Wheel alignment.** Track width is 290.3 mm. The front and rear hip motor axes are 78.5 mm apart on each side. Both wheel centers matched in height and fore-aft position in the saved pose and four additional sampled poses.
- **Interference.** The chassis cleared the new mounts in the saved pose. Local overlaps remain between gear teeth, motors and links, and motors and brackets.
- **Pending checks.** Full leg travel, gear meshing and physical jumps still need testing. Verify motor directions and joint zero positions before using the existing PID firmware.

[Full CAD notes (Chinese)](../docs/mechanical-notes.md#镜像对称方案) · [File sizes and SHA-256 hashes](native-manifest.json) · [License and attribution](../LICENSE.md)
