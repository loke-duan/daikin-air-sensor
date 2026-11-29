# Daikin Air Sensor 0.2.2-alpha.1

这是 Daikin Air Sensor 的首个公开发布版本，基于 ESPHome 2026.11.0，为大金 G1（BRY88AA151K）与 G2（BRY88AB151K）空气传感器提供接入 Home Assistant 的社区固件。

本次以 `0.2.2-alpha.1` 发布，保留此前开发迭代的版本编号，目前仍处于 Alpha 测试阶段。

## 主要功能

- 支持温湿度、PM2.5、CO₂ 及对应型号的 VOC／TVOC 数据读取。
- 对 G1／PM2005 和 G2／PM2105 应用参照原厂固件核对的温湿度、PM2.5、CO₂ 及 VOC／TVOC 计算修正。
- G1 提供 VOC 原始电压、VOC Relative Score 和 VOC Level；G2-PM2105 提供原生 TVOC 与原厂显示口径的 TVOC Stock 估算值。
- G2 提供 SGP30 基线学习、保存、有效期内恢复及相关状态诊断。
- 三路空气质量指示灯可分别设置 Off／Auto 模式，并调整触发阈值。
- 支持热点配网、Home Assistant 加密 API、OTA 更新及物理按键长按清除 Wi-Fi 配置。

## 验证情况与已知限制

G1 与 G2-PM2105 已完成本版本编译、镜像检查和实机 OTA，重启后已通过加密 API 核对版本及实体命名；本轮记录的 55 项测试通过。

当前仍有以下限制：

- G2-PM2005 提供配置入口，但缺少实机验证，对应原厂数值修正尚未确认。
- G2 甲醛扩展模块暂未适配。
- G2 长期基线学习、保存及断电恢复仍待持续验证。
- VOC Relative Score 为相对分数，VOC Level 为等级，均不代表 VOC 浓度；TVOC Stock 为原厂显示口径的估算值。

## 安装与使用

首次安装需要通过 USB 转 TTL 烧录，建议先备份原厂固件。请选择与设备及 PM 模块对应的配置或固件：首次烧录使用 `factory.bin`，后续 OTA 使用 `ota.bin`。接线、配网、构建及更新方法见仓库 [README](../README.md)。

感谢 ESPHome 及社区作者公开的拆机教程、驱动、协议研究与硬件资料，完整致谢见 [README](../README.md#致谢)。

欢迎通过 Issues 反馈问题，请附上设备型号、PM 模块型号、固件版本、复现步骤及已去除凭据的相关日志。

本项目采用 **GPL-3.0-only** 许可证，完整条款见 [LICENSE](../LICENSE)。本项目为社区项目，与大金官方无隶属或背书关系。
