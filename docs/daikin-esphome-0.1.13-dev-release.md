## 版本说明

这是本项目的 `0.1.13-dev` 开发版本，基于 ESPHome 2026.11.0 构建，供有刷机经验的用户体验和反馈。

目前 **G1 / PM2005** 和 **G2 / PM2105** 已完成真机测试，测试中暂未发现严重问题；**G2 / PM2005 尚未完成真机验证**。开发版本仍可能存在未发现的问题，欢迎通过 [Issues](https://github.com/loke-duan/daikin-air-sensor/issues) 反馈，并附上设备型号、固件版本和相关日志。

## 固件选择

请根据设备代际和 PM 传感器型号选择对应固件，G2 的两个版本请勿混刷。

| 设备 | PM 传感器 | 首次刷入文件 | 真机验证 |
| --- | --- | --- | --- |
| G1（BRY88AA151K） | PM2005 | `daikin-g1.firmware.0.1.13-dev.factory.bin` | 已完成 |
| G2（BRY88AB151K） | PM2005 | `daikin-g2-pm2005.firmware.0.1.13-dev.factory.bin` | 尚未完成 |
| G2（BRY88AB151K） | PM2105 | `daikin-g2-pm2105.firmware.0.1.13-dev.factory.bin` | 已完成 |

## 首次刷入与配网

**从原厂固件首次切换到本项目时，必须通过 USB 转 TTL 串口刷入。** 本项目的分区布局与原厂固件不兼容，不能直接通过原厂 OTA 升级。

1. 建议先备份原厂固件，并确认设备型号与所选固件一致。
2. 按照 [README 的首次烧录与接线说明](https://github.com/loke-duan/daikin-air-sensor#首次烧录)，将对应的 `factory.bin` 文件写入地址 `0x000000`。
3. 刷入后通过设备的配网热点设置 Wi-Fi。热点名称以 `Setup` 结尾，密码为 `12345678`。
4. 接入 Home Assistant 时，使用附件 `secrets.yaml` 中的 `api_encryption_key`。

## 密钥与 OTA 更新

三份预编译固件均使用**专门为本次发布准备的同一组 API 加密密钥和 OTA 密码**构建，对应凭据见附件 `secrets.yaml`。

> **请注意：附件中的凭据会随本版本公开，所有使用这些预编译固件的设备共用这组凭据。** 如需每台设备使用独立凭据，请自行生成密钥和 OTA 密码并编译固件。仅修改本地 `secrets.yaml` 不会改变设备上已写入的凭据。

首次刷入本项目固件后，后续可通过 ESPHome OTA 更新，操作方法见 [README 的 OTA 更新说明](https://github.com/loke-duan/daikin-air-sensor#ota-更新)。使用项目的 `tools/ota.py` 时，需将与设备当前凭据一致的 `secrets.yaml` 放在项目的 `devices/` 目录下。

**本次附件中的三个 `factory.bin` 均用于串口首次刷入，不是 OTA 更新包。** 后续 OTA 更新应使用对应型号的 `firmware.ota.bin`。

## 已知限制

- 传感器数据尚未做精度校准，目前仅进行了数据换算、滤波和有效性检查。
- G1 的 `VOC Relative Score` 是基于传感器原始电压换算的相对指标，不代表经校准的 VOC 浓度。
- G2 的甲醛模块暂未适配。

## SHA-256 校验

下载后可核对以下 SHA-256 值，确认固件文件完整。

```text
34ed616f534efa92c0d8ff3c481be97d5603930652c209a0298058da211757ce  daikin-g1.firmware.0.1.13-dev.factory.bin
3c367a226636941eab66f22e961701822679d733586480607dd9b29109bcbe83  daikin-g2-pm2005.firmware.0.1.13-dev.factory.bin
516677deb9e0cb83000eac3880352e054ca1cb093f67da286f1a49e0a32c234c  daikin-g2-pm2105.firmware.0.1.13-dev.factory.bin
```

Linux 下可使用以下命令计算文件的 SHA-256 值：

```sh
sha256sum daikin-*.firmware.0.1.13-dev.factory.bin
```
