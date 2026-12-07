# 初代 EOS 7D · Magic Lantern 2.0.6 简体中文版

默认目标为**初代 Canon EOS 7D，佳能固件 2.0.6**。首次启动默认使用简体中文，覆盖主菜单、常用选项、帮助、模块介绍和 7D 专用的 RAW 1:1 裁切提示。在「设置 → 语言」按 `SET` 可即时切换英文和简体中文。语言资源缺失或损坏时会保留可用语言，首次启动时回退为英文。未收录的运行时文字会显示原文。

2.0.6 的基础移植曾由原作者在一台 EOS 7D 上测试。本分支验证了交叉编译、ZIP 结构以及 ARM 上的中文资源加载。中文版本的实际机身启动和拍摄功能仍待验证。[原移植的实测记录](platform/7D.206/README.md#status)

## 更新已有的 Magic Lantern 卡

1. 在佳能菜单中确认机身是初代 EOS 7D，固件号为 `2.0.6`。备份 CF 卡和已有设置。[佳能 2.0.6 固件说明](https://www.usa.canon.com/support/canon-product-advisories/firmware-notice-eos-7d-firmware-version-2-0-6)
2. 使用已启用启动标志的机身和一张已设为可启动的 CF 测试卡。将本分支生成的 ZIP 解压到卡根目录，配套更新 `autoexec.bin` 和整个 `ML/` 目录。
3. 关机后插卡再开机。按删除键打开菜单，检查中文和「设置 → 语言」。先确认基本功能，再按需在「模块」里启用 RAW 录制等模块。

这个 ZIP 用于从 CF 卡启动，包内没有安装 `.FIR`。`2.0.3` 的 `ML-SETUP.FIR` 对应旧固件。若机身尚未启用启动标志，请先查看原移植的 CF 卡说明，其中也标注了 7D 2.0.6 首次 USB 安装的验证范围。[CF 卡准备说明](platform/7D.206/README.md#installing-on-a-cf-card)

## 构建

在 Ubuntu 或 WSL2 的 Ubuntu 中准备 GNU Make、主机 C 编译器、ARM 交叉编译器、Python 3、Docutils 和 ZIP 工具。若使用单独下载的 Arm GNU 工具链，将 `ARM_BINPATH` 指向其 `bin` 目录。交叉编译验证使用 Arm GNU Toolchain 13.3.Rel1。

```bash
sudo apt update
sudo apt install --no-install-recommends git build-essential gcc-arm-none-eabi \
  binutils-arm-none-eabi libnewlib-arm-none-eabi python3 python3-docutils zip unzip

git clone --branch 7d-206-zh https://github.com/Guanlang/magiclantern_simplified_7D.206_Chinese.git
cd magiclantern_simplified_7D.206_Chinese
make -C platform/7D.206 -j"$(nproc)"
python3 tools/localization/check_7d_package.py platform/7D.206/build/magiclantern.zip
```

构建会生成 `platform/7D.206/build/magiclantern.zip`，其中有 `autoexec.bin`、`ML/modules/7D_206.sym`、20 个模块和 `ML/LANG/`、`ML/fonts/` 中的中文资源。`make -C platform` 也默认构建 2.0.6，并在 `platform/build/` 留一份带日期的 ZIP。

改过模块后，先运行 `make -C modules clean` 再重新打包。换工具链或编译选项时，同时执行 `make -C platform/7D.206 clean`。平台目录和模块目录的构建说明可查阅[开发指南](developer_guide/04_00_building_ML.md)。

## 修改源码和翻译

| 路径 | 用途 |
| --- | --- |
| `platform/7D.206/` | 2.0.6 构建目标、机身差异、模块清单。该平台复用 `platform/7D.203/` 中仍适用的头文件。 |
| `src/language.c`、`src/language_file.c` | 读取 CF 卡词库，管理语言切换和资源回退。 |
| `data/localization/zh_cn.json` | 引用的基础简体中文词库。 |
| `data/localization/7d206.json` | 7D 补译与用词修订。`source` 必须与英文原文一致，修改 `translation` 后重新构建 ZIP。格式化文字保留 `%d`、`%s` 等参数。 |
| `data/fonts/zh_cn.bfn` | 机内中文字库。构建会直接打包此文件。 |
| `modules/`、`scripts/` | 可选模块和 Lua 脚本。调整入包模块时，同步检查 `modules/Makefile` 和 `platform/7D.206/modules.included`。 |

包校验若报告缺字，用 Pillow 和指定版本的 Noto Sans CJK SC 补充字形，再重新构建。原字体输入的 SHA-256 是 `2c76254f6fc379fddfce0a7e84fb5385bb135d3e399294f6eeb6680d0365b74b`。[固定版本的原始字库](https://github.com/ryulin456/magiclantern_simplified/blob/6f1bb16b853c8046a05c68f86f7ac02e4a727691/data/fonts/source/NotoSansCJKsc-Regular.otf)

```bash
python3 tools/localization/extend_font.py data/fonts/zh_cn.bfn data/localization/zh_cn.json \
  --overlay data/localization/7d206.json --source-font /path/to/NotoSansCJKsc-Regular.otf \
  --output data/fonts/zh_cn.bfn
```

## 源码与许可

- 2.0.6 平台和相关模块来自 `ssh-den` 的 7D 移植。本分支保留原移植的固件签名、内存边界和模块加载检查。[固定移植提交 `6ada3b4`](https://github.com/ssh-den/magiclantern_simplified_7d/tree/6ada3b49a5c4a0d01a1850771d4579b8ea4d9580)
- 语言加载器、基础词库和 BFNT 字库来自 `ryulin456` 的 R4 源码。7D 的补译和新增字形与基础资源一起打包。[中文项目](https://github.com/ryulin456/magiclantern-zh) · [固定 R4 提交 `6f1bb16`](https://github.com/ryulin456/magiclantern_simplified/tree/6f1bb16b853c8046a05c68f86f7ac02e4a727691)
- Magic Lantern 代码遵循 GPLv2，字体遵循 SIL OFL 1.1。[代码许可](COPYING) · [Noto Sans SC 许可](doc/OFL-NotoSansSC.txt) · [Noto Sans CJK 许可](doc/OFL-NotoSansCJK.txt)
