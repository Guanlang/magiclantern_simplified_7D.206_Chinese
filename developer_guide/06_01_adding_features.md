## 使用 EDMAC

以下是仍待核对的开发笔记，地址示例来自 EOS 200D。

### 通道

DryOS 的一个全局数组记录 EDMAC 寄存器地址及对应的 `ModeInfo`。每个元素描述一个通道，DIGIC 8 及更新世代称为端口。一个元素可以有如下内容。

```text
uint D0004100h channel_addr
uint 2C05h     ModeInfo
```

`channel_addr` 往往按组分布，组内的相邻地址相隔 `0x100`，组间相隔可能较大。EDMAC 单元本身可能还有未分配给 DryOS 的寄存器。

在 200D 上，该数组从 `0x66264` 开始，共有 `0x35` 个元素。笔记中将它命名为 `DmacInfo_global`。许多 EDMAC 函数都使用这个数组，包括 `ConnectReadEDmac()`。相关函数通常先检查索引范围。200D 的最大通道索引为 `0x34`。

### 资源

EDMAC 资源是可通过 EDMAC 使用的设备。代码中也用「Engine Resources」称呼这些设备。

笔记中将资源的顶层结构称为 `ResourceInfo_global`。它用 `blockNum` 索引。200D 上的 `0x10998` 保存指向这个全局结构的指针。该数组有 `0x37` 项，每项占 8 字节、包含两个指针，总共 `0x1b8` 字节。数组中的每项是包含条目的资源区块。区块 0 用于写入，区块 1 用于读取，区块 2 和 3 都可读写。两者可能分别表示读写与写读两个方向。

历史的 Magic Lantern 代码有时将区块 2 和 3 称为「连接」。有些地方具体称区块 2 为「写连接」、区块 3 为「读连接」。阅读旧代码时要结合实际的资源访问方式判断。

`ResourceInfo_global` 的每个元素保存两个 `ResInfo_entry *` 指针，分别为 `entry_prev` 和 `entry_next`。区块中首个条目的前向指针和最后一个条目的后向指针会指向 `ResourceInfo_global` 中相应的指针对。在遍历时必须先检查地址，再决定能否读取 `ResInfo_entry` 的字段。空区块的两个指针均指向其中第一个指针的地址。

### 锁定资源

调用 EDMAC 前，先为需要使用的资源创建设备锁，再尝试获得该锁。向 `CreateResLockEntry()` 传入一个紧凑的 `{u16 entryIndex, u16 blockNum}` 数组以及元素数量。每个数组元素指向一个区块中的资源。一个锁可以横跨多个区块，之后可以用它尝试一次取得全部资源，失败时可以按普通错误处理。

Magic Lantern 把资源的区块号和条目索引合并存入 `uint32_t`。例如下式表示区块 1（读取）的条目 `i`。

```c
resource = 0x00010000 + i; /* 读取 EDMAC 通道 */
```

`edmac.c` 中 `read_edmacs[]` 和 `write_edmacs[]` 的来源仍待核对。笔记认为这些值可能分别来自读区块 1 和 3、写区块 0 和 2，也有记录只提到区块 0 和 1。

<div style="page-break-after: always; visibility: hidden"></div>
