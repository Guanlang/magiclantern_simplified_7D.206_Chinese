### ICU、MPU 与 JPCORE

ICU、MPU 与 JPCORE 的接口细节待补充。

### Lime

通常只需要使用套接字 API。200D 的电源控制改动中有与 Lime 相关的细节。

### DMA

DMA 可以在设备间高速传输数据，减少 CPU 占用。相机需要在便携设备的算力限制下处理大量图像数据，因此有专门的 DMA 硬件。

Magic Lantern 可以通过 MMIO 访问两类 DMA 单元。这里将只做简单线性复制的单元称为 XDMAC，将能从传感器数据中高效提取子图像的单元称为 EDMAC。EDMAC 是「Engine DMA Controller」的缩写，佳能用「Engine」一词指图像处理等硬件设备。

### XDMAC

g3gg0 最早在 600D 上找到 XDMAC。[原始开发讨论](https://groups.google.com/g/ml-devel/c/7EJwZIbLfbI)

早期相机的 XDMAC 有 4 个通道，通道结构映射到 `0xc0a1_0000 + (0x10000 * chan_index)`。写入传输参数后，再设置控制寄存器开始传输。

较新的机型通道更多，例如 200D 有 8 个。MMIO 地址可能已移到 `0xc920_0000` 附近，具体位置待核对。

`dma_memcpy()` 是桩函数中使用的一种 XDMAC 接口，调用会阻塞到复制完成。还有一个接收 CBR 的异步变体，在复制完成时通知调用者。较早的 Magic Lantern 文档讨论过异步形式，当前代码使用阻塞形式。

调用 `dma_memcpy()` 时，DMA 的配置方式可能随来源或目标内存的缓存属性、对齐情况等改变，性能差异可能很大。具体哪些因素影响最大，因机型而异。Magic Lantern 更常用 EDMAC，它通常更快，还能高效复制画面中的矩形裁切区域。

下方是地址 `0xc0a1_0000` 处的数据结构示意。

```c
struct xdmac_mmio
{
    uint32_t control_reg; // 0x1 启用，0x8000_0000 复位并禁用
    uint32_t unk_01; // 用途未知。配置时写入 0x00，最低两位必须为 0
    uint32_t control_bits;
    uint32_t unk_02;
    uint32_t unk_03;
    uint32_t unk_04;
    uint32_t src;
    uint32_t dst;
    uint32_t count; // 传输计数，忽略最低两位
};

// control_bits 中与传输相关的标志。
// -------- ------1- -------- -------1   写入该组合以开始传输
// -------- -------- -------- -------1   启动传输
// -------- -------- -------- ---1----   递减源地址
// -------- -------- -------- --1-----   源地址保持不变
// -------- -------- -------- -1------   递减目标地址
// -------- -------- -------- 1-------   目标地址保持不变
// -------- -------1 -------- --------   源和目标地址之差的低 5 位为 0 时设置
// -------- ------1- -------- --------   启动时设置，可能用于启用中断
// 1------- -------- -------- --------   反转字的大小端顺序
//
// 0x30001 与快速传输有关。源和目标地址的相对偏移应按 0x20 对齐。
```

这些标志、结构和行为没有在所有机型上验证。不同机型可能有不同的标志含义或缓冲区对齐要求。

### EDMAC

EDMAC 可从一块较大的内存中高效复制矩形图像。比如图像以连续数据存储并含有黑边，可为传输设置一系列偏移量，以近似内存总线的速度复制其中去除黑边的区域。该硬件还支持其他传输形状。[佳能 EDMAC 相关专利](https://www.google.com/patents/US7817297)

下图是专利图 11a 的简化版。

![EDMAC 复制区域](images/edmac_diagram.png){.wide}

`edmac.h` 中的结构定义了复制时使用的分块和偏移。

```c
struct edmac_info
{
    unsigned int off1a;
    unsigned int off1b;
    unsigned int off2a;
    unsigned int off2b;
    unsigned int off3;
    unsigned int xa;
    unsigned int xb;
    unsigned int ya;
    unsigned int yb;
    unsigned int xn;
    unsigned int yn;
};
```

分块可以重叠，也可留空隙，由偏移参数决定。简化图未绘制这些情况。传输一段连续字节时，大多数字段可以保留为 0，用 `xn` 和 `yn` 定义面积等于需要复制字节数的矩形。[EDMAC 开发笔记](06_01_adding_features.md)

### ADTG

ADTG 是 Analog Devices 为模拟图像传感器读出设计的定制器件。具体型号未知，AD9826 可能是功能相似的器件。[AD9826 数据手册](https://www.analog.com/media/en/technical-documentation/data-sheets/AD9826.pdf)

传感器的信号采集和放大在模拟域完成，随后由模数转换器（ADC）转换，结果写入 RAM 供 ICU 处理。可配置的精确定时器控制传感器行和列的读出时长。

ICU 可以用 DryOS 函数将缓冲区中的命令字依次发送给 ADTG，以设置图像大小、ISO 等。根据机型和器件所控制的部分，命令字宽度为 16 位或 32 位。ADTG 包含 CMOS 传感器读出、ADC 和定时器等不同部分，可以分别配置。Magic Lantern 的文档习惯把 CMOS 控制单列，把其他部分统称为 ADTG。「寄存器」指其中一些命令字用某个字段选择的器件内部寄存器。

Magic Lantern 通过这些接口微调帧率、选择图像采集尺寸（包括实时取景和裁切录像）及实现双 ISO 拍摄。降低果冻效应、提高帧率等方向仍在摸索。

`adtglog2` 能以易读、跨机型相近的格式将命令记录到卡。把功能移植到新机型时可对照日志。命令格式主要随传感器世代变化，与 DIGIC 世代的关系较弱。

以下是 6D2 的一段示例日志。

```text
CMOS_write, time: 24461,  LR: e0302d23, buf_addr: 415a7ae8
    data: 0d03a440 10717220 21a30100 3c120000 4476520a 50000010 60000021 72000000
          80000008 98210ba0 a0000000 d000e9f1 e00009f1 ffffffff
```

大多数命令字的含义仍待确认。目前知道第一项中对 CMOS 寄存器 `0xd` 的配置使传感器以 ISO 1600 采样。`0x0d03a110` 对应 ISO 200。最后一项标记命令缓冲区的结尾，始终采用器件要求的位宽来表示 -1。Magic Lantern 可将第一项改成 `0x0d03a040`，让相邻行分别以 ISO 100 和 1600 采样。

可以记录两组不同 ISO 的日志并比较差异。设置完 ISO 后实际拍一张照片，因为只变更菜单设置可能不会发出相关命令。DIGIC 4、5 的机型看起来使用 NZR 编码。

<div style="page-break-after: always; visibility: hidden"></div>
