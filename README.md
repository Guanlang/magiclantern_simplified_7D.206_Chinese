#  EOS 7D · Magic Lantern 2.0.6 简体中文版

适用于** Canon EOS 7D，固件版本 2.0.6**。首次启动默认使用简体中文，覆盖主菜单、常用选项、帮助、模块介绍和 7D 专用的 RAW 1:1 裁切提示。在「设置 → 语言」按 `SET` 可即时切换英文和简体中文。语言资源缺失或损坏时会保留可用语言，首次启动时回退为英文。未收录的运行时文字会显示原文。

本分支验证了交叉编译、ZIP 结构以及 ARM 上的中文资源加载。中文版本的实际机身启动和拍摄功能仍待验证。[原移植的实测记录](platform/7D.206/README.md#status)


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
