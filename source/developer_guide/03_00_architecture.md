# Magic Lantern 架构

## 运行 Magic Lantern 代码

DryOS 内置从 `autoexec.bin` 加载并运行代码的功能，默认关闭。它可能是佳能用于工程调试或测试的功能。

### 设置相机引导标志

DryOS 只有在闪存中的引导标志已设置时，才会尝试运行 `autoexec.bin`。传统的 Magic Lantern 安装方法是通过佳能固件更新功能加载专用 FIR 文件，由该文件设置引导标志。EOS 7D 2.0.6 的准备方式和验证范围见[本平台说明](../platform/7D.206/README.md#installing-on-a-cf-card)。

设置引导标志是 Magic Lantern 安装过程直接写入相机的持久改动。其他持久变化可能由 DryOS 间接造成，例如保存 Magic Lantern 修改过的佳能属性。错误的属性值可能导致相机失去响应，直到把属性重置。因此处理属性时需要检查对应机型使用的数据长度和值域。

### 准备可引导的 CF 卡

可引导的卡具有 DryOS 会检查的引导标记，例如 `EOS_DEVELOP` 和 `BOOTDISK`。[卡引导标记工具源码](../tools/card-flags/edit_card_flags.py)

### 加载 autoexec.bin

启用相机引导标志后，DryOS 会检查卡与 `autoexec.bin`。

- 如果卡未设为可引导，相机照常启动。
- 如果卡可引导，卡的根目录里却缺少 `autoexec.bin`，相机会停在启动阶段。需要关闭相机并取下电池。只从可引导的卡中删除 Magic Lantern 文件就会造成这种情况。格式化会清除卡的引导标记。
- 如果卡可引导且根目录下有 `autoexec.bin`，DryOS 会将文件内容复制到 RAM 中的 `0x800000`，并从该地址开始执行。

`autoexec.bin` 是 Magic Lantern 构建生成的主程序。这时 DryOS 尚未完成启动和硬件初始化。Magic Lantern 先执行少量准备工作，再将控制权交还给佳能的初始化代码，以便 DryOS 继续启动，并在后续阶段启动 Magic Lantern。

### 启动过程细节

移植到新相机时，早期启动故障往往很难调试。了解这段代码如何执行，有助于定位故障发生在加载、重定位还是初始化阶段。已经支持的机型上，通常的功能开发多发生在操作系统启动后的应用层。

DryOS 从 `0x800000` 执行 `autoexec.bin` 的第 0 个字节。入口在 `reboot.c` 中，符号为 `_start`。早期汇编例程完成检查后，把控制权交给同一个文件中的 `cstart()`。

`cstart()` 检查当前机型是否符合预期。通过检查后，把 `autoexec.bin` 中的主要程序复制到另一个安全地址。DryOS 后续会复用 `0x800000` 一带的 RAM，目标地址要避开系统会使用的内存。常见做法是在启动过程中缩小操作系统的堆，使 Magic Lantern 可以使用预留的空间。

```c
blob_memcpy(
    (void*) RESTARTSTART,
    &blob_start,
    &blob_end
);
```

`blob_start` 和 `blob_end` 界定 `autoexec.bin` 中的一段区域。构建系统把 `magiclantern.bin` 放进去。这个文件从普通 ELF 可执行文件 `magiclantern` 生成，去掉了在机身上运行时不需要的数据。这样机身只需容纳精简后的二进制，同时开发者仍可在本地用 ELF 文件的符号调试。

然后，`autoexec.bin` 完成少量与机型有关的初始化，再跳转到新程序的入口地址 `RESTARTSTART`。该地址在平台 Makefile 中定义，由 `src/magiclantern.lds.S` 用来链接 `magiclantern`。7D.206 的地址为 `0xC60000`。

`entry.S` 指定打包后的程序入口，并跳转至平台实现的 `copy_and_restart()`。不同机型按内存布局和硬件能力选用不同的实现。EOS 7D 2.0.6 的配置如下。

```makefile
ML_BOOT_OBJ = boot-d45-ch.o
```

对应实现位于 `src/boot-d45-ch.c`。`copy_and_restart()` 将佳能的早期初始化代码复制到可写的 RAM，修正重定位会影响的指令（例如 PC 相对寻址），并调整部分函数指针及数据。修改后的初始化代码会保留 Magic Lantern 占用的内存，再继续启动 DryOS。

旧代码中的 `ROMBASEADDR` 指佳能主固件的入口，也就是引导程序之后、负责启动操作系统的代码。此名称已改为 `MAIN_FIRMWARE_ADDR`，历史代码可能仍保留旧名。主固件地址与 ROM 基址应分别核对。

启动过程可按以下调用顺序排查。

1. DryOS 将 `autoexec.bin` 加载到 `0x800000`，执行 `reboot.c` 中的代码。
2. `cstart()` 将其中的 `magiclantern.bin` 复制到预留的 RAM。
3. 代码跳到 `RESTARTSTART`，执行相机所用的 `copy_and_restart()`。
4. 佳能初始化代码在 RAM 中完成重定位和相应调整，随后开始执行。
5. DryOS 完成初始化，Magic Lantern 进入正常运行阶段。

<div style="page-break-after: always; visibility: hidden"></div>
