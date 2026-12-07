# 构建 Magic Lantern

## 构建系统

Magic Lantern 使用 GNU Make，部分步骤由 Python 3 脚本执行。可以用 `make -j6` 并行构建。本分支的构建入口、依赖安装和 ZIP 校验命令见[根目录 README](../README.md#构建)。Linux 和 Windows 均可构建，上游也有 macOS 构建经验。

相机的标准构建产物是 ZIP，其中有位图、字体和 Lua 脚本等资源，还包含可在运行时选择加载的二进制模块。主程序名为 `autoexec.bin`。满足相机的引导条件时，DryOS 会查找这个名称并加载程序，原理参见[架构](03_00_architecture.md)。7D 的 CF 卡要求见[平台说明](../platform/7D.206/README.md#installing-on-a-cf-card)。

构建系统的主要入口如下。

| 文件 | 用途 |
| --- | --- |
| `Makefile.globals` | 平台和模块共用的工具链、编译器及参数 |
| `platform/Makefile` | 平台构建及打包的公共规则 |
| `modules/Makefile` | 模块构建规则及默认模块集合 |
| `platform/7D.206/Makefile` | EOS 7D 2.0.6 的配置及入口 |

## 构建目标示例

以下命令从仓库根目录执行。在 Windows 的 MSYS2 中构建时，沿用 README 中的工具链环境和 `make` 变量参数。

```sh
make -C platform/7D.206 -j6
```

构建固件版本 2.0.6 的 EOS 7D，按需构建选定的模块。主产物是 `platform/7D.206/build/magiclantern.zip`。`make -C platform/7D.206 clean` 只清理这个机型的构建产物。通常可按处理器核心数选择并行任务数，有时增加到逻辑处理器数还能加速。

```sh
make -C platform -j6
```

构建 EOS 7D 的同一个包，并把 ZIP 以带日期的文件名复制到 `platform/build/`。`make -C platform clean` 清理 `platform/build/` 和 `platform/7D.206/build/`。

```sh
make -C modules/bench -j6
```

只构建 `bench` 基准测试模块，产物在 `modules/bench/build/`。`make -C modules/bench clean` 清理该模块。

```sh
make -C modules -j6
```

构建 7D 的默认模块集合，产物在 `modules/build/`。`make -C modules clean` 清理此目录和默认模块各自的构建目录。修改模块后，重新打包前先清理模块，避免平台构建继续使用旧的模块文件。

## 编译选项

- `CONFIG_QEMU=y` 为 QEMU 启用兼容性处理和专用调试输出。只在模拟器中使用这种构建。把它放进实机会导致相机可能卡死，需要取出电池。调试加载器时，可先用这个选项在 QEMU 中检查启动过程。
- `FATAL_WARNINGS=y` 将编译警告视为错误，适合检查开发改动。上游期望支持的机型和模块能在正常的工具链环境中通过这一检查。

```sh
make -C platform/7D.206 -j6 CONFIG_QEMU=y FATAL_WARNINGS=y
```

Make 不会把选项值的变化识别为构建依赖。更换工具链或调整编译选项时，先清理受影响的平台和模块，再开始构建，避免旧的二进制文件混入产物。

<div style="page-break-after: always; visibility: hidden"></div>
