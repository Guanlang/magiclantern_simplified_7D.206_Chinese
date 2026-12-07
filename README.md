# Magic Lantern for Canon EOS 7D

此分支的目标是**初代 EOS 7D，佳能固件 2.0.3**。请先在相机设置菜单核对固件版本。仓库名包含 `7D.206_Chinese`，现有移植目录是 `7D.203`，相机菜单沿用原版，本文提供中文说明。固件为 2.0.6 的机身需要对应版本的移植。可查阅[独立的 7D 2.0.6 实验移植](https://github.com/ssh-den/magiclantern_simplified_7d/tree/dev/platform/7D.206)。

## 获取并构建

使用 Ubuntu 24.04 或 WSL2 中的 Ubuntu。默认 Makefile 从 `/usr/bin` 查找 ARM 工具链。若使用 Arm 官方工具链压缩包，把 `ARM_BINPATH` 设为解压后的 `bin` 目录。此分支用 Arm GNU Toolchain 13.3.Rel1 做过交叉编译。

```bash
sudo apt update
sudo apt install --no-install-recommends git build-essential gcc-arm-none-eabi \
  binutils-arm-none-eabi libnewlib-arm-none-eabi python3 python3-docutils zip unzip

git clone --branch 7d-only https://github.com/Guanlang/magiclantern_simplified_7D.206_Chinese.git
cd magiclantern_simplified_7D.206_Chinese

make -C platform/7D.203 -j"$(nproc)"
unzip -t platform/7D.203/build/magiclantern.zip
```

生成的 `platform/7D.203/build/magiclantern.zip` 包含 `autoexec.bin`、已有的 `ML-SETUP.FIR`、`ML/modules/7D_203.sym`、模块和其他运行资源。`make -C platform` 也构建 7D，并在 `platform/build/` 留一份带日期的 ZIP。

若修改了模块，先清理模块输出，再重新打包。切换编译器或构建选项时，同时清理模块和机身输出。

```bash
make -C modules clean
make -C platform/7D.203 clean
make -C platform/7D.203 -j"$(nproc)"
```

`rst2html` 或 `rst2html5` 找不到时，检查 `python3-docutils`。编译器找不到 `wchar.h` 等 C 库头文件时，检查 `libnewlib-arm-none-eabi`。`make -C modules -j"$(nproc)"` 可单独构建模块。

## 在相机上使用

本分支的构建属于开发验证，尚未在真机上验证。首次使用 Magic Lantern 时，使用有真机记录的 `7D203` 历史构建，例如 `lua_fix.2020Dec28.7D203`。具体步骤见[7D 历史版真机安装记录](https://github.com/marcpauner/eos7d-magiclantern-lab/blob/main/docs/02-magic-lantern.md#installing-on-the-camera-done-by-hand-at-your-own-risk)。

1. 核对机身为初代 EOS 7D、佳能固件为 2.0.3。备份 CF 卡并充满电池。
2. 按所用历史构建的说明准备 CF 卡。将 ZIP 的内容解压到卡根目录，使 `autoexec.bin`、`ML-SETUP.FIR` 和 `ML/` 位于同一层。首次安装按历史版说明从佳能的「固件版本」菜单启动 `ML-SETUP.FIR`，按屏幕提示完成。
3. 重启后，使用机身的删除键打开 Magic Lantern 菜单。在 Modules 页启用需要的模块，再重启加载。按住 `SET` 开机可在当前会话跳过 Magic Lantern。
4. 开发测试时使用单独的 CF 卡，并让 `autoexec.bin`、`ML/` 和 `.sym` 来自同一次构建。卸载或关闭机身启动标志时，按所用历史构建的卸载说明操作。

## 修改代码

| 路径 | 用途 |
| --- | --- |
| `scripts/` | Lua 脚本。可从 `hello.lua` 开始，修改脚本后放到卡上的 `ML/scripts/`，并在相机上启用 `lua` 模块。仅修改卡上的脚本时可以直接替换文件。 |
| `platform/7D.203/features.h` | 决定 7D 编译哪些内置功能。修改后重新构建机身包。 |
| `platform/7D.203/gui.h` | 7D 的按键和界面事件映射。 |
| `src/` | 共享功能源码，例如 `menu.c`、`shoot.c` 和 `raw.c`。其中的编译条件也用于保留平台差异。 |
| `modules/` | 可选模块和共享依赖。`platform/7D.203/modules.included` 决定入包清单，`modules/Makefile` 指定默认构建的模块。新增入包模块时同步更新这两处。 |
| `platform/7D.203/consts.h`、`internals.h`、`stubs.S` | 7D 2.0.3 的机身参数、核心配置和 ROM 函数入口。修改前用同版本固件核对，再做真机测试。 |
| `platform/7D_MASTER.203/`、`installer/7D.203/` | 7D 的另一颗 DIGIC 和旧安装器源码，供移植和排错时参考。日常构建直接打包仓库已有的 `platform/7D.203/ML-SETUP.FIR`。 |

可以先改脚本、菜单文字或单个模块，再检查对应的构建产物。相机界面的汉字还需要字库覆盖及文字渲染支持。`CONFIG_QEMU=y` 供模拟器调试使用，真机测试包使用默认配置重新干净构建。7D 的双 DIGIC 启动限制意味着 QEMU 只能为早期启动提供部分验证。[7D 的 QEMU 实测记录](https://github.com/marcpauner/eos7d-magiclantern-lab/blob/main/docs/03-qemu.md#what-works-and-where-it-stops)

Magic Lantern 根据 GPLv2 分发。许可证见 [COPYING](COPYING)，项目背景见 [Magic Lantern 上游仓库](https://github.com/reticulatedpines/magiclantern_simplified)。
