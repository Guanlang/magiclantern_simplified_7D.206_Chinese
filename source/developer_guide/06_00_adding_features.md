# 功能实现与移植示例

## 启用现有功能

先在平台配置与源码中找到相应的 `FEATURE_*` 或 `CONFIG_*` 开关。追踪使用该开关的代码，核对它依赖的桩函数、硬件和模块在目标机型是否可用，再构建并验证。EOS 7D 的固件差异与可用模块见[平台说明](../platform/7D.206/README.md)。开关的完整移植示例待补充。

<div style="page-break-after: always; visibility: hidden"></div>
