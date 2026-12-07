# EOS 7D 2.0.6

这是 Magic Lantern 面向 Canon EOS 7D 固件 2.0.6 的实验性移植。它以 7D.203 的移植为基础，本目录只覆盖 2.0.6 有差异的部分。请自行评估运行风险。

## 构建

从仓库根目录构建本平台。依赖包括 GNU Make、本机 C 编译器、Arm GNU 交叉工具链（`arm-none-eabi`）、Python 3、Docutils 和 ZIP 工具。交叉工具链自行解压安装时，将 `ARM_BINPATH` 指向其 `bin` 目录。各系统的完整命令见[根目录 README 的构建章节](../../README.md#构建)。在 macOS 上尝试构建时，将 GNU Make、GNU coreutils 和 GNU sed 放到 `PATH` 中系统工具之前。

产物为 `platform/7D.206/build/magiclantern.zip`。其中包含 `autoexec.bin`、配套资源、选定的 `ML/modules/*.mo` 文件，以及 `7D_206.sym` 符号表。各模块的中间产物汇总在 `modules/build/`。本平台的包用于已经准备好可引导的 CF 卡。

<a id="installing-on-a-cf-card"></a>

## 在 CF 卡上安装

可以在读卡器中用 MLinstall 准备 CF 卡，需要时也可以通过 USB 设置相机的引导标志。通过 USB 设置标志这一步在运行固件 2.0.6 的 EOS 7D 上仍待验证。[MLinstall 项目](https://github.com/petabyt/mlinstall)

将 `magiclantern.zip` 解压到准备好的 CF 卡根目录，使 `autoexec.bin` 和 `ML` 目录位于卡的最顶层。关闭相机后插入 CF 卡，再开启相机。

<a id="status"></a>

## 原移植的实机验证状态

原移植作者在一台 EOS 7D 上完成了以下检查。中文分支的验证情况见[仓库 README](../../README.md)。[原始 2.0.6 移植](https://github.com/ssh-den/magiclantern_simplified_7d/tree/6ada3b49a5c4a0d01a1850771d4579b8ea4d9580)

- 相机引导、ML 菜单、保存和读取设置。
- 佳能 H.264 视频、间隔拍摄和峰值对焦。
- selftest 的「Stubs API test」，下列两项差异之外的检查全部通过。
- bench 内存基准测试，保持缓存锁定。
- mlv_rec 在 x1 和通过 crop_rec 启用「RAW 1:1（佳能 x5）」时的录制。
- dual_iso 静态照片。
- file_man、arkanoid。

以下模块可以构建，实机功能还待验证。`mlv_lite`、`mlv_snd`、`mlv_play`、`silent`、`pic_view`、`img_name`、`deflick`、`ettr`、`autoexpo`、`adv_int`、`dot_tune`、`edmac`、`lua`。

已知的两项自检差异如下。

- `snprintf(buf, 3, "%d", 1234)` 返回 4。2.0.6 中佳能的 `vsnprintf` 按 C99 返回未截断时的长度，缓冲区里的输出会正确截断。
- 自动对焦测试中的一处 `HALFSHUTTER_PRESSED` 检查可能失败。禁用自动对焦时，这个测试发送按键事件后立即读取状态，其他位置会稍作延时再读取。

## 固件结构

- EOS 7D 使用双 DIGIC 4。ML 在从 CPU 上运行，其 ROM 起始地址为 `0xFF010000`，签名为 `0xAB3E8EFF`。负责控制传感器的主 CPU 有自己的 ROM 和 RAM。两颗 CPU 上同一 RAM 地址指向不同的存储区域，从 CPU 的 `MEM()` 无法直接读取主 CPU 的 RAM。
- `stubs.S` 定义了 2.0.6 的全部 172 个桩符号。其他多数头文件复用 7D.203 的对应文件，`consts.h` 只覆盖有变化的项。
- `GMT_FUNCTABLE` 为 `0xFF511914`，2.0.3 的地址为 `0xFF51193C`。
- 2.0.6 的 `0xFF05A6DC` 不用于刷新频率补丁。主从 CPU 的刷新频率与 GOP 缓存改动均未移植。
- `CONFIG_CRASH_LOG`、`CONFIG_AUTOBACKUP_ROM` 和 `CONFIG_TSKMON` 均已禁用。

### 与主 CPU 通信

依次优先使用以下方式。

1. 使用佳能属性，让佳能固件协调两颗 CPU。例如通过 `PROP_LV_DISPSIZE` 选择 1/5/10 倍，其中 x5 可获得原生的 1:1 RAW（2520 × 1226，无像素合并或跳行）。
2. 读取或写入主 CPU 的数据时，使用有边界检查的 IPC 传输。验证地址和长度，确认请求成功入队，并设置等待回调的超时。即使超时，也让缓冲区保持有效，直到完成回调执行。dual_iso 用这种方式访问 ISO 表，其主 CPU 地址与 2.0.3 相同。
3. 修改主 CPU 所运行的代码，需要主 CPU 上的处理程序以及能够确认改动的通信协议。`ml_rpc_*` 辅助函数依赖 2.0.3 的主 CPU 载荷，而本移植没有加载这个载荷。

避免在 PropMgr 中阻塞等待。属性处理函数只负责更新状态，等相机空闲后再由 ShootTask 发出需要等待的请求。

下面是从 2.0.6 主 CPU ROM（基址 `0xFF800000`）中找到的地址及其从 CPU 上的对应地址。

| 对象 | 从 CPU | 主 CPU |
| --- | --- | --- |
| ADTG 写入 | `FF2C0918` | `FF90DECC` |
| CMOS 写入 | `FF2C0B10` | `FF90E0C4` |
| 传感器参数 | `FF101F68` | `FF863880` |
| StartupLiveViewDevice | `FF1D4F04` | `FF8C4CC4` |
| ChangeSrModeLiveViewDevice | `FF1D5D90` | `FF8C5B50` |
| SIO 根结构／启用标志 | `18E08` / `18E0C` | `14FC4` / `14FC8` |
| LvTgDriver 根结构 | `97E8` | `7FC4` |
| ADTG／CMOS 指针槽 | `981C` / `9820` | `7FF8` / `7FFC` |

调用 CMOS 写入函数时，`r0` 是一个 `uint16_t` 列表，末尾为 `0xFFFF`。调用 ADTG 写入函数时，`r0` 为片选值，`r1` 是一个 `uint32_t` 列表，末尾为 `0xFFFFFFFF`。上游 crop_rec 会在单 DIGIC 相机上挂接这两个函数。7D 只有主 CPU 会写传感器，所以挂接从 CPU 的相应函数无法实现这种控制。

这些函数地址只适用于这里分析的固件版本。核对指令和调用者后再移植地址，不能根据 2.0.3 的地址直接加减固定偏移量。

## 内存布局

ML 位于佳能 `AllocateMemory` 堆的最高地址一段。佳能通过 `0xFF011F2C` 处的 `MOV r1, #0xD00000` 设置堆的结束地址。`boot-d45-ch.c` 将该指令替换为 `MOV r1, #0xC60000`（见 `HIJACK_CACHE_HACK_BSS_END_*`），从而为 ML 保留 `0xC60000..0xD00000`（640 KiB）。

- `RESTARTSTART` 为 `0xC60000`。调整此值时须同步修改补丁指令和 `heap-bounds.lds`。当 ML 超出预留空间时，链接脚本会使构建失败。
- 代码与 BSS 大约占用 534 KiB，剩余约 100 KiB。
- 启动并加载多个模块后，`AllocateMemory` 堆约有 1.3 MB 可用。可用内存少于 1 MiB，或最大连续空闲区块小于 512 KiB 时，模块加载器拒绝加载。

## 本移植中的核心改动

以下改动由 Makefile 中的 `CONFIG_7D206_FULL_CORE` 启用。

- 读取属性（`property.c`、`property-contracts.h`）。分派器在调用各读取函数前检查属性的长度是否满足相应需求。无效的缓冲区会清理并丢弃。在 7D 上，对焦模式、拍摄类型、自动 ISO 和半按快门状态均为 2 字节，白平衡偏移为 1 字节。ROM 中没有 `0x80040040` 和 `0x8005002F`，因此不注册这两项。
- 写入属性（`property-writes.h`）。`prop_request_change` 只接受允许列表内的属性 ID，数据长度必须精确匹配，关机过程中也不进行写入。文件夹编号范围为 100 到 999，文件编号范围为 0 到 9999。属性会存入 NVRAM，增加允许写入的项之前，应查明机身实际使用的数据长度和值域。
- 启动顺序（`init.c`）。佳能固件可能在注册属性处理函数时推送初始值，因此要先创建所有核心队列和信号量，再注册处理函数。最后才安装实时取景状态对象的挂接点。
- `state-object.c` 只在对象符合 2.0.6 的布局时挂接 LVState，否则 ML 不启动自己的任务。
- `reboot.c` 在复制 ML 之前检查 CP15 缓存的组织方式。指令缓存与数据缓存各 8 KiB，4 路组相联，缓存行长 32 字节。
- 模块（`module.c`）。模块加载等待 ML 启动完成，关机时停止加载，并记录结果。可从「模块 → 加载器状态」查看失败原因。模块链接期间不保存设置。
- 在关闭 ML 菜单时保存设置，关机时不再保存。

## 7D 的模块行为

- crop_rec 的「RAW 1:1（佳能 x5）」会在关闭菜单时将实时取景切换到 x5，关闭该功能后恢复之前的放大倍率。录像过程中会延后恢复。本端口不提供其余上游预设。
- mlv_rec 的缓冲槽保持锁定，直到该槽的 DMA 完成，然后将槽标记为已填满。必须确认写入任务已经退出，才能释放缓冲区。
- pic_view 和 mlv_play 使用软件解码无损 RAW（`modules/silent/lj92-preview.h`）。7D 不具备它们在其他机型上使用的硬件解码器。
- dual_iso 与主 CPU 的 IPC 传输有超时限制。超时后，双 ISO 功能禁用至下次重启。
- bench 在 7D.206 上进行内存基准测试时保持缓存锁定，因为 ML 的引导补丁保存在锁定的缓存行中。
