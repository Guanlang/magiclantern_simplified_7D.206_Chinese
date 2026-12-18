![logo](logo.png)
# EOS 7D · Magic Lantern 2.0.6 简体中文版

适用于 **Canon EOS 7D，固件版本 2.0.6**。首次启动默认使用简体中文，覆盖主菜单、常用选项、帮助、模块介绍。在「设置 → 语言」按 `SET` 可即时切换英文和简体中文。  

> **运行与移除声明**　本版为 CF 卡启动的非安装版，不覆盖佳能原厂固件，避免了刷写原厂固件的风险。要从卡上移除魔灯，请先备份，然后在机身内格式化CF卡。

这是面向 Canon EOS 7D 固件 2.0.6 的实验性移植。请自行评估运行风险。
## 使用步骤
1.需要先用 MLinstall 准备 CF 卡---[MLinstall 项目](https://github.com/petabyt/mlinstall),这一步可以通过读卡器将CF卡插入电脑来进行.  
2.同样的,相机也需要用 MLinstall开启启动标志.  
3.将压缩包[magiclantern-7D.206-zh-CN--test.zip](https://github.com/Guanlang/magiclantern_simplified_7D.206_Chinese/releases)解压到 CF 卡根目录。  
4.将 CF 卡插入相机，开机后按 **删除** 键进入魔灯界面.

**[使用手册](manual.md)** 

## FilmLab 胶片暗房（实验版）

- **7D 机内直出**　使用本分支配套的 7D.206 测试包，启用 `filmlab.mo` 并重启。在「拍摄 → 胶片暗房」上下选片，左右打开十款风格列表，按 `SET` 应用或 `MENU` 取消。按 `Q` 再按 `SET` 将新 JPG 保存到卡根目录的 `FILMLAB/`，按下摇杆中键查看成片。RAW+JPG 只读取 CR2 内置 JPEG。首次测试请用备用卡，详见[操作和限制](manual.md#胶片暗房)。仓库根目录的旧版测试 ZIP 不含此模块。
- **机内颗粒**　每款风格自带[默认颗粒强度](manual.md#机内颗粒)，按照片的拍摄 ISO 自动减弱，ISO 3200 起关闭附加颗粒。
- **Windows 调色**　支持解码普通 CR2、调整强度、曝光和颗粒，另存全尺寸 JPG 或对比图。详见[操作与构建说明](tools/filmlab/README.md)。

## 项目结构

```text
仓库根目录/
├── tools/filmlab/                      # Windows 胶片暗房、命令行和测试
├── manual.md                           # 7D 拍照设置、实时取景标记和后期处理
├── magiclantern-7D.206-zh-CN--test.zip  # 用于 CF 卡启动的测试包
└── source/
    ├── src/                            # Magic Lantern 核心、菜单与语言加载
    ├── include/                        # 公共头文件
    ├── platform/
    │   ├── 7D.206/                     # 2.0.6 的机身配置、Makefile 和模块清单
    │   ├── 7D.203/                     # 2.0.3 平台，部分头文件由 2.0.6 复用
    │   └── 7D_MASTER.203/              # 2.0.3 的主 DIGIC 代码
    ├── modules/                        # RAW 录像、裁切等可选模块
    │   └── filmlab/                    # 机内选片、预览解码和共用 C 调色引擎
    ├── scripts/                        # 相机端 Lua 脚本
    ├── data/
    │   ├── localization/
    │   │   ├── zh_cn.json              # 基础简体中文词库
    │   │   └── 7d206.json              # 7D 2.0.6 的补译和用词修订
    │   ├── lang/                       # 机内语言资源清单
    │   └── fonts/                      # 机内字体，含中文字库 zh_cn.bfn
    ├── Makefile.globals                # 平台和模块共用的构建设置
    ├── build_tools/                    # 构建时使用的工具
    ├── tools/localization/             # 生成词库、补充字形和校验 ZIP
    ├── installer/7D.203/               # 2.0.3 的安装器源码
    ├── developer_guide/                # 开发指南
    └── doc/                            # 代码风格、配置和随包说明
```



## 致谢
 1.[Canon EOS 7D (firmware 2.0.6)](https://github.com/ssh-den/magiclantern_simplified_7d/tree/6ada3b49a5c4a0d01a1850771d4579b8ea4d9580)  
 2.[Magic Lantern](https://github.com/reticulatedpines/magiclantern_simplified)


## 已进行的实机验证

- 相机引导、ML 菜单、保存和读取设置。
- 间隔拍摄和峰值对焦。
- selftest 的「Stubs API test」，下列两项差异之外的检查全部通过。
- bench 内存基准测试，保持缓存锁定。
- dual_iso 静态照片。

----
    以下模块可以构建，实机功能还待验证。`mlv_lite`、`mlv_snd`、`mlv_play`、`silent`、`pic_view`、`img_name`、`deflick`、`ettr`、`autoexpo`、`adv_int`、`dot_tune`、`edmac`、`lua`。
=======


