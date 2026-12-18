# FilmLab 胶片暗房 · Windows 实验版

用 7D 的普通 JPG、JPEG 或 CR2 在本地比较十种原创风格。风格名表示视觉参考，未使用富士官方 LUT。本目录提供桌面程序，请勿把这些文件复制到 CF 卡的模块目录。机内版见[胶片暗房手册](../../manual.md#胶片暗房)。

## 快速使用

1. 保持 `FilmLab.exe` 和 `film.dll` 在同一目录，双击程序。按 `Ctrl+O` 选片，也可以拖入一张照片。
2. 在列表里单击，或按 `1` 至 `9` 和 `0` 选中配方。按 `Enter` 应用，按 `Esc` 取消选择。按住预览图或空格键可看原图，松开恢复。
3. 初次比较建议用强度 100%、曝光 0 EV、颗粒 0。调整强度时，曝光补偿独立生效。强度也控制颗粒混合比例。黑白配方在强度低于 100% 时保留部分颜色。
4. 点「导出对比图」生成含原图和十种预览的 JPG。按 `Ctrl+S` 以质量 95 保存已应用风格的全尺寸 JPG。选新文件名，程序拒绝覆盖原片和已有输出。

| 快捷键 | 配方 | 建议观察 |
|---|---|---|
| 1 | 经典正片 / Classic Chrome | 红色和绿色收敛，阴影偏冷 |
| 2 | 经典负片 / Classic Negative | 青色阴影、暖色高光，夜景可试 70% |
| 3 | 鲜艳反转片 / Velvia | 提高反差和彩度，检查花瓣与霓虹细节 |
| 4 | 银盐黑白 / Acros | 加强明暗分离，可试颗粒 15 |
| 5 | Fujichrome Velvia 50 风格 | 深蓝、浓绿、高反差 |
| 6 | Kodak Gold 200 风格 | 金色高光、暖色中间调 |
| 7 | 日系清新 | 明亮柔和、阴影偏青 |
| 8 | REALA ACE 风格 | 中性日光、自然色彩 |
| 9 | ASTIA 风格 | 柔和肤色、明快蓝天 |
| 0 | Portra 400 风格 | 暖调人像、柔和高光 |

## RAW 支持和限制

- JPG 使用 Windows 图像解码器。CR2 通过 [LibRaw C API](https://www.libraw.org/docs/API-C.html) 解码传感器数据，使用可用的拍摄白平衡和 sRGB 输出。需匹配程序位数的可信 `libraw.dll`。搜索顺序为环境变量 `FILMLAB_LIBRAW` 指定的绝对路径、程序目录、程序旁的 `libraw.path` 文本文件中记录的绝对路径。若更换库，重启程序。
- 7D 样片的 CR2 解码尺寸为 5202 × 3465，机内 JPG 为 5184 × 3456。原图对比以当前文件为准。两者的裁切、基准亮度和色彩可能不同。导出不复制 EXIF、ICC 配置或定位信息。
- 预览先缩小再调色。导出从全尺寸图重新计算，颗粒按像素生成。曝光补偿作用于解码后的 8 位 sRGB，不能恢复已剪裁的高光。请用普通单 ISO 照片，本版不检测或合成 Dual ISO。
- 两端共用调色引擎。相机模块用 JPEG 各块的直流分量生成预览，CR2 取内嵌 JPEG。Windows 使用 LibRaw 解码 CR2，基准色彩和机身预览可能不同。

## 构建与测试

在 64 位 Windows 安装 VS 2022 的 C++ 桌面工具、Windows SDK 和 .NET Framework 4.8。从仓库根目录运行以下命令。脚本先运行原生测试，再生成桌面端、命令行和 DLL。用 `x86` 匹配 32 位 LibRaw，用 `x64` 匹配 64 位库。

```powershell
.\tools\filmlab\build.cmd x86
.\tools\filmlab\build\x86\FilmLab.exe
```

也可将输出目录和解码库的绝对路径作为第二、三个参数传入。脚本仅在输出目录生成指向外部库的 `libraw.path`，不复制该库。

```powershell
.\tools\filmlab\build.cmd x86 "D:\FilmLab" "D:\MLVApp\libraw.dll"
```

命令行的 `--compare` 只输出对比图，`--all` 还会另存十张全尺寸 JPG。最后三个可选参数为强度 0–100、曝光步数 −6 至 6（每步 1/3 EV）、颗粒 0–100。省略时使用 100、0、0。

```powershell
$cli = ".\tools\filmlab\build\x86\FilmLab.Cli.exe"
& $cli --compare "D:\Photos\IMG_0001.JPG" ".\proof"
& $cli --all "D:\Photos\IMG_0001.CR2" ".\prints" 80 -1 15
```

## 修改配方

用本机 GCC 可直接测试相机端的解码和显示代码。在仓库根目录运行，最后一行传入来自 7D 的普通横拍、竖拍样片。

```powershell
$fl = 'source/modules/filmlab'
gcc -std=c11 -O2 -Wall -Wextra -Werror -I $fl "$fl/engine/film.c" tools/filmlab/test_photos.c -o test_photos.exe
.\test_photos.exe
gcc -std=c11 -O2 -Wall -Wextra -Werror -I $fl "$fl/engine/film.c" "$fl/decode.c" "$fl/display.c" tools/filmlab/test_preview.c -o test_preview.exe
.\test_preview.exe "D:\Photos\IMG_0001.JPG" "D:\Photos\IMG_0002.CR2"
```

`test_photos.c` 覆盖 720 种目录排列，检查机内版按主文件名合并 RAW+JPG、优先选择 CR2、单独 JPG、双向切换和首尾循环。佳能回放删除需要在实机上另行验证。

以下测试运行与机内相同的 JPEG 解码、滤镜和编码代码。传入一个全新的输出路径，末尾的 0 至 9 按上表顺序从经典正片到 Portra 400。请保持断言开启。测试先模拟取消、写入失败和截断输入，再导出完整 JPG。另用独立看图软件核对成片尺寸、方向和拍摄参数。

```powershell
gcc -std=c11 -O2 -Wall -Wextra -Werror -I $fl "$fl/engine/film.c" "$fl/decode.c" "$fl/jpeg.c" tools/filmlab/test_export.c -o test_export.exe
.\test_export.exe "D:\Photos\IMG_0001.CR2" ".\CN000101.JPG" 1
```

在 `source/modules/filmlab/engine/film.c` 的 `recipes` 中调整九点曲线、色度混合矩阵和阴影、高光偏移。重新编译后用相同输入和参数比较。引擎只需一份约 15 KB 的状态，按行处理 RGB/BGR。桌面程序仍会在内存中保留整图。

`test_engine.c` 覆盖曝光单调性、零强度、边界色、不同配方、黑白通道、RGB/BGR 顺序和分段处理一致性。修改后另用横拍和竖拍的同名 CR2、JPG 检查方向、色彩、文件尺寸和重名保护。
