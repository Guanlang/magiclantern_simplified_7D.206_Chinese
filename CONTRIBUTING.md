# 参与 Magic Lantern 开发

Magic Lantern 可以扩展佳能 EOS 相机的功能。欢迎对探索相机内部机制、分析未公开的系统行为或改善现有功能感兴趣的开发者参与。Magic Lantern 可以在 Linux 和 Windows 上构建，上游也有 macOS 构建经验。

可以从这些工作入手。

- 维护现有机型支持，主要使用 C。
- 为新机型编写移植代码，可能会用到 C、Ghidra 或 IDA Pro 等逆向工程工具，以及 ARM 汇编。
- 维护构建、仿真和项目基础设施，涉及 GNU Make、Python、QEMU 及自动化。
- 根据下文的资料完善文档，即使没有编程经验也能参与。

开发中较费时间的部分是观察和理解相机的行为，再想办法让相机执行所需的操作。如果你刚接触编程或 Git，也可以先从能够独立验证的小改动开始。维护者可以在审阅时协助你熟悉项目的约定。

## 本分支与上游项目

本仓库是面向 Canon EOS 7D 固件 2.0.6 的简体中文分支。下文提到的 `dev` 分支、多机型支持与合并流程是上游项目的约定。上游最初着力支持 DIGIC 6 及更新平台（如 5D Mark IV、750D 和 200D），也持续维护已有机型的支持并整合早期机型的移植代码。[Magic Lantern 上游仓库](https://github.com/reticulatedpines/magiclantern_simplified)

较早的代码可以在历史仓库中查阅。[Heptapod 仓库](https://foss.heptapod.net/magic-lantern/magic-lantern) · [Bitbucket 历史仓库](https://bitbucket.org/hudson/magic-lantern)

## 资料与交流

Magic Lantern 始于 2009 年。项目资料分布在源码、论坛和新闻组中，早期部分 IRC 讨论没有留下记录。开发环境的问题可以到 Discord 或论坛询问。

- 阅读项目早期的开发经过。[项目起源](https://trmm.net/Magic_Lantern_firmware/)
- 记录问题、文档或需要长期查阅的讨论。[官方论坛](https://www.magiclantern.fm/forum/)
- 进行简短问答或实时开发讨论。[Magic Lantern Discord](https://discord.gg/srY7GhQjYN)
- 查阅早期开发讨论。[ML 开发新闻组](https://groups.google.com/g/ml-devel)
- 查找已有资料。旧 Wiki 部分内容较早，新 Wiki 仍在补充。[旧 Wiki](https://magiclantern.fandom.com/wiki/Magic_Lantern_Firmware_Wiki) · [新 Wiki](https://wiki.magiclantern.fm/)

## 构建

这个分支在仓库根目录运行 `make -C platform/7D.206 -j8` 可以构建相机固件包。请先按 README 准备工具链，构建后运行 ZIP 校验脚本。安装需要已具备引导条件的 CF 卡。[各系统的依赖和构建命令](README.md#构建) · [CF 卡说明](platform/7D.206/README.md#installing-on-a-cf-card)

修改模块源码后，平台的打包步骤可能继续使用旧模块。先运行 `make -C modules clean`，再重新构建平台包。

## 版本控制和贡献流程

项目使用 Git，并托管在 GitHub 上。采用 GitHub 专用功能时，应尽量保留相同的本地操作方式。例如，使用 GitHub Actions 执行的测试也应能在本地运行。

### 许可

向 Magic Lantern 提交的代码及代码修改须采用与 GNU GPL 第 2 版兼容的许可。如果无法判断兼容性，请向项目维护者确认。[许可英文原文](COPYING) · [非官方简体中文译文](COPYING.zh-CN.md)

### 上游工作流程

向上游贡献时，在自己的复刻仓库中从上游 `dev` 分支创建工作分支，完成修改后向上游开拉取请求。上游通过 `merge --ff-only` 更新 `dev`。如果 `dev` 在合并前已有更新，请把工作分支变基到最新的 `dev` 上。这样做能保持 `dev` 的提交历史线性。

对本分支的修改以 `7d-206-zh` 为基线。

### 提交

提交消息要交代改动的原因。较复杂的改动可在一行标题之后补充正文，说明范围及验证方法。标题可以用受影响的机型或子系统作前缀，例如 `5D4: fix misclassification of this cam as Dual Digic`、`compositor: SX740 support` 或 `gcc warnings: fix 5D2 bad intptr_t usage`。[上游提交消息示例](https://github.com/reticulatedpines/magiclantern_simplified/commit/1d4363410031a7efb29e0aff24bc2cafd2a2dc1c)

每个提交应是一个可独立理解的改动，可以跨多个文件。大型功能尽量拆成几个能够单独说明和验证的提交。如果开发过程中引入了错误，随后又撤销了那项改动，可在提交拉取请求前整理这两次提交。

### 源码注释

许多代码依赖佳能相机未公开的行为。请在相应位置说明已经观察到的行为、代码为何这样写、以及如何复现或测试。必要时写一段完整的注释，例如说明为什么需要等待反光镜稳定，以及省略等待时串口会打印哪条错误信息。

### 改动范围与验证

面向单个机型的改动应保持其他机型的既有行为。可以把只适用于部分机型的功能限制在相应机型，能安全支持更多机型时再扩大范围。验证力度应与改动的影响相称，风险较高的功能可以先用配置开关关闭，完成验证后再启用。

- 界面改动可以先在 QEMU 中测试，有条件时也可用实机验证。
- 涉及硬件交互的改动需要实机测试。QEMU 无法覆盖所有硬件行为。
- 引导程序的改动应先在 QEMU 中充分测试。上游的通用改动还应覆盖多个 DIGIC 世代的实机。早期启动故障可能没有错误提示。

提交前确认目标可构建且没有新增编译警告。本分支还应运行 7D ZIP 校验。上游合并前，已向用户开放的完整功能还需充分的实机测试，并运行已有的 QEMU 测试。[开发指南中的构建目标](developer_guide/04_00_building_ML.md)

使用大语言模型辅助准备上游贡献时，请参阅[大语言模型使用政策](LLM_POLICY.md)。
