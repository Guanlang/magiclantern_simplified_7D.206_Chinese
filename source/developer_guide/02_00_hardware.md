# 硬件

## 概述

可以把一台相机看成一个由处理器和外设组成的分布式系统。各设备可以通过中断、共享内存或消息传递通信。设备之间的连线和可用的通信方式取决于硬件，实际开发时需要在目标机型上确认。部分硬件的功能仍在研究。

### DIGIC

DIGIC（佳能也写作 DiG!C）是佳能相机的主要专用集成电路（ASIC）。它包含一颗或多颗运行主操作系统的 ARM 核心，以及数字信号处理器（DSP）、高精度定时器等外设。

Magic Lantern 对 DIGIC 4 和 5 的支持较成熟。上游也为 DIGIC 6 和 7 做了移植，DIGIC 8 和 X 的支持有限，仍有影响稳定性的问题待定位。佳能在 DIGIC 8 之后采用了 DIGIC X 的命名。

本文有时用 D4 简写 DIGIC 4，用 D678 表示 DIGIC 6 至 8 等多个世代。[DIGIC 资料](https://en.wikipedia.org/wiki/DIGIC) · [Magic Lantern Wiki](https://wiki.magiclantern.fm/digic)

### 主处理器

从 Magic Lantern 的角度，执行其代码的处理器称为 ICU，DryOS 的许多代码也运行在这里。另一颗重要的处理器称为 MPU。大致来说，ICU 负责用户界面和计算量较大的任务。MPU 负责电池管理、开关和按键等底层任务。MPU 会检测开机事件并唤醒 ICU，也可在电池仓盖打开等情况下关闭相机。

下表列出这些 DIGIC 世代使用的 ARM 架构。

| 世代 | 指令集及处理器特点 |
| --- | --- |
| DIGIC 4、5 | ARMv5TE。单颗 DIGIC 通常是单核心，可以通过缓存锁定改变实际执行的部分 ROM 指令。 |
| DIGIC 6 | ARMv7-R，具有内存保护单元（英文缩写 MPU，与上文的相机处理器同名）。有主从 CPU，可能位于同一芯片。目前没有证实通用的 ROM 代码替换方式。 |
| DIGIC 7、8、X | ARMv7-A，双核共用 RAM。有完整的内存管理单元（MMU），可通过映射替换较大范围的 ROM 代码。ARM GIC 提供处理器间中断，DryOS 还提供至少两种远程过程调用（RPC）方式。 |

这些机型均支持 Thumb 指令。佳能所说的双 DIGIC 机型可能有两颗独立芯片。例如 EOS 7D Mark II 配备两颗 DIGIC 6，近似于双插槽系统。EOS 7D 则有双 DIGIC 4，主从 CPU 各有其 ROM 和 RAM。[EOS 7D 2.0.6 固件结构](../platform/7D.206/README.md)

有些相机用较早世代的副 DIGIC 芯片处理特定任务，例如 EOS-1D X 的主处理器是 DIGIC 5，自动曝光另由 DIGIC 4 处理。

一些世代有普通版和「+」版，例如 EOS 5D Mark III 的 DIGIC 5+。这些型号似乎沿用同一基本设计，可能用更小的制造工艺和更高的时钟频率。佳能宣称部分型号的性能差距达到三倍。对逆向分析而言，已知差异不大。

### 专用处理器

某些专用任务通过 API 或消息传递交给其他处理器。外部代码通常只接触接口，因此这些设备内部的机制了解得较少。

对吞吐量或延迟要求高的操作，例如 JPEG 或视频压缩，可能由专用加速电路执行。部分世代也发现了 FPGA 的迹象。早期机型可能先用 FPGA 实现，之后再转为 ASIC。

具备网络功能的相机通常把网络处理分配给其他设备。DIGIC 7、8 和 X 上有采用 Xtensa 指令集、内部称作 Lime 的处理器。ICU 可以向 Lime 发送命令，Lime 可能直接控制 Wi-Fi 芯片。

### 其他外设

相机还通过内存映射输入输出（MMIO）控制大量外设。例如 DMA 控制器负责数字数据传输。ADTG 可能是控制传感器读出时序的器件，由数字配置控制模拟部分。

ICU 和其他处理器可通过 MMIO 地址配置、控制外设，或读取外设状态。

<div style="page-break-after: always; visibility: hidden"></div>
