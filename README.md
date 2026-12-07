# EOS 7D · Magic Lantern 2.0.6 简体中文版

适用于 **Canon EOS 7D，固件版本 2.0.6**。首次启动默认使用简体中文，覆盖主菜单、常用选项、帮助、模块介绍和 7D 专用的 RAW 1:1 裁切提示。在「设置 → 语言」按 `SET` 可即时切换英文和简体中文。语言资源缺失或损坏时会保留可用语言，首次启动时回退为英文。未收录的运行时文字会显示原文。

本分支验证了交叉编译、ZIP 结构以及 ARM 上的中文资源加载。中文版本的实际机身启动和拍摄功能仍待验证。[原移植的实测记录](platform/7D.206/README.md#status)

## 构建

可在 **Ubuntu、Windows 的 WSL2 Ubuntu 或 Windows 的 MSYS2** 中构建。源码包含 shell 脚本，构建命令请在相应的 Bash 终端中运行。以下示例使用 `7d-206-zh` 分支。

### Ubuntu 或 WSL2 Ubuntu

如果 Windows 还未安装 WSL2，可先在管理员 PowerShell 中运行 `wsl --install -d Ubuntu`，再打开 Ubuntu 终端。建议将 WSL 构建用的仓库放在 Ubuntu 的主目录（如 `~/src`）。[Microsoft 的 WSL 安装说明](https://learn.microsoft.com/windows/wsl/install)

```bash
sudo apt update
sudo apt install --no-install-recommends git build-essential gcc-arm-none-eabi \
  binutils-arm-none-eabi libnewlib-arm-none-eabi python3 python3-docutils zip unzip

git clone --branch 7d-206-zh https://github.com/Guanlang/magiclantern_simplified_7D.206_Chinese.git
cd magiclantern_simplified_7D.206_Chinese
make -C platform/7D.206 -j"$(nproc)" READELF=arm-none-eabi-readelf
python3 tools/localization/check_7d_package.py platform/7D.206/build/magiclantern.zip
```

交叉编译验证使用了 Arm GNU Toolchain 13.3.Rel1。若改用官网下载的 Linux 版工具链，先将 `ARM_BINPATH` 指向解压后工具链的 `bin` 目录，并把它加入 `PATH`，然后再运行上面的构建和校验命令。

### Windows（MSYS2，无需 WSL）

1. 安装 MSYS2，打开 **MSYS2 UCRT64** 终端。先运行 `pacman -Syu`。如果提示关闭终端，重新打开 UCRT64 终端并再次运行更新命令。[MSYS2 安装与更新说明](https://www.msys2.org/)
2. 在 UCRT64 终端安装 GNU Make、打包工具、Git 和本机 C 编译器。

   ```bash
   pacman -S --needed git make zip unzip mingw-w64-ucrt-x86_64-gcc
   ```

3. 安装 Windows 版 Python 3（验证用的是 3.13），使 PowerShell 能运行 `python`。在 PowerShell 中建立虚拟环境，安装 Docutils，并提供构建脚本调用的 `python3.exe`。示例使用 `C:\toolchains`。[Python Windows 下载](https://www.python.org/downloads/windows/)

   ```powershell
   python -m venv C:\toolchains\ml7d-python
   & C:\toolchains\ml7d-python\Scripts\python.exe -m pip install docutils==0.21.2
   Copy-Item C:\toolchains\ml7d-python\Scripts\python.exe C:\toolchains\ml7d-python\Scripts\python3.exe
   ```

4. 下载 Arm GNU Toolchain **13.3.Rel1** 的 Windows ZIP，选 `mingw-w64-i686-arm-none-eabi`。解压到无空格的路径。下例假定解压后可以在 `C:\toolchains\arm-gnu-toolchain-13.3.rel1-mingw-w64-i686-arm-none-eabi\bin` 找到 `arm-none-eabi-gcc.exe`。[Arm GNU Toolchain 下载页](https://developer.arm.com/downloads/-/arm-gnu-toolchain-downloads)

5. 回到 **MSYS2 UCRT64** 终端准备源码。克隆时保留脚本的 LF 换行符。若已经克隆且脚本使用 LF，可直接进入已有目录。用 `git ls-files --eol build_tools/git_summary.py modules/last_change_info.sh` 查看，`w/lf` 表示工作区使用 LF。

   ```bash
   git clone -c core.autocrlf=false --branch 7d-206-zh \
     https://github.com/Guanlang/magiclantern_simplified_7D.206_Chinese.git
   cd magiclantern_simplified_7D.206_Chinese
   ```

   若已有副本显示 `w/crlf`，可将下面命令中的第一个路径改成已有仓库的路径，从该仓库已提交的 `7d-206-zh` 分支创建一份使用 LF 的本地构建副本。

   ```bash
   git clone -c core.autocrlf=false --branch 7d-206-zh \
     /c/path/to/magiclantern_simplified_7D.206_Chinese ml7d-build
   cd ml7d-build
   ```

6. 在仓库根目录运行以下命令。工具链和 Python 装到了其他位置时，替换相应的路径。`cygpath` 将 Windows 版交叉编译器返回的 `libgcc.a` 路径转换成 MSYS2 可用的格式。

   ```bash
   export ARM_BINPATH=/c/toolchains/arm-gnu-toolchain-13.3.rel1-mingw-w64-i686-arm-none-eabi/bin
   export PATH="/c/toolchains/ml7d-python/Scripts:$ARM_BINPATH:$PATH"
   export PYTHONUTF8=1

   arm_libgcc=$(cygpath -u "$(arm-none-eabi-gcc -print-libgcc-file-name)")
   make -C platform/7D.206 -j8 READELF=arm-none-eabi-readelf ARM_LIBGCC_A="$arm_libgcc"
   python3 tools/localization/check_7d_package.py platform/7D.206/build/magiclantern.zip
   ```

### 产物与重新构建

构建会生成 `platform/7D.206/build/magiclantern.zip`，其中有 `autoexec.bin`、`ML/modules/7D_206.sym`、20 个模块和 `ML/LANG/`、`ML/fonts/` 中的中文资源。`make -C platform` 也默认构建 2.0.6，并在 `platform/build/` 留一份带日期的 ZIP。在 MSYS2 中使用此入口时，沿用上面 `make` 命令的两个变量参数。

改过模块后，先运行 `make -C modules clean` 再重新打包。换工具链或编译选项时，同时执行 `make -C platform/7D.206 clean`。改过 `doc/README.user` 等随包的静态文件后，也先清理平台构建目录再打包。平台目录和模块目录的构建说明见[开发指南](developer_guide/04_00_building_ML.md)。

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

