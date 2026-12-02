# Daikin Air Sensor

本项目是基于 ESPHome 2026.11.0 的 ESP32 固件项目，支持大金 G1 **BRY88AA151K** 与 G2 **BRY88AB151K** 两代空气传感器。

当前源码版本：**0.2.2-alpha.1**

- 本固件参考原厂固件，对G1/PM2005 与 G2/PM2105做了温湿度、PM2.5、CO₂与VOC/TVOC公式修正，不再取传感器原始数值。
- 本固件不提供精度标定功能，因为原厂固件无此功能。
- G2参照原厂固件提供自动基线校准功能，G1无需额外增加自动校准流程。
- G1 固件中新增了一条 **VOC Relative Score**，因为原始输出是电压，不方便观察，原厂固件中并未提供此数据。
- G1新增无单位 **VOC Level**，G2新增 **TVOC Stock** 算法和公式来源于原厂固件。
- 暂未适配 G2 的甲醛模块，因为缺少相关硬件。
- 暂未对搭载 **PM2005** 的 G2 做原厂公式修正，因为缺少固件无法确认，当前公式来源于上游项目。

## 首次烧录

1. 首次烧录需准备一个 TTL 刷机板，可搜索「USB 转 TTL」。
2. 按照视频教程进行拆解：[G1 拆解教程](https://www.bilibili.com/video/BV1Mk4y1n7Qx)、[G2 拆解教程](https://www.bilibili.com/video/BV1PY4y1y7sE/)。
3. 连接 `Power&IIC` 排线到 PCB 板，其他传感器和面板不连接不影响烧录。短接 `GND` 和 `GPIO0` 后上电，上电后松开即进入下载模式。
4. TTL 刷机板设置为 **3 V 电平**，将 PCB 板的 `RXD`、`TXD`、`GND` 分别连接到 TTL 刷机板的 `TX`、`RX`、`GND`。
5. 可参考以下命令刷入固件，建议备份原有固件。

   ```sh
   python3.14 -m venv .venv
   source .venv/bin/activate
   pip install -U esptool
   esptool --chip esp32 --port /dev/ttyUSB0 flash-id
   esptool --chip esp32 \
     --port /dev/ttyUSB0 \
     --baud 460800 \
     write-flash 0x000000 \
     daikin-*.firmware.*.factory.bin
   ```

## OTA 更新

本固件无后台管理页面，可通过 ESPHome 通道完成 OTA 更新。

默认 OTA 更新读取 `devices/secrets.yaml`，并通过加密 API 核对设备身份，文件内容如下：

```yaml
api_encryption_key: "设备当前使用的Base64 API密钥"
ota_password: "设备当前使用的OTA密码"
```

```sh
python3.14 -m venv .venv
.venv/bin/python -m pip install "esphome==2026.11.0"
.venv/bin/python tools/ota.py \
  --device [hostname].local \
  --firmware *firmware.ota.bin
```

若主机名无法解析，将 `--device` 后的地址替换为路由器中查到的设备当前 IP。

也可以手动指定设备当前的 OTA 密码，无需 `devices/secrets.yaml`：

```sh
.venv/bin/python tools/ota.py \
  --device daikin-g1.local \
  --firmware firmware.ota.bin \
  --otapw '设备当前使用的OTA密码'
```

指定 `--otapw` 时始终以参数为准，不读取本地 secrets 或设备 YAML，也不进行加密 API 身份核对；仍检查固件型号、格式和 OTA 槽容量。请确认目标地址与固件型号对应。该参数只用于本次上传认证，不修改固件中的密码。

> **提示：** 设备处于配网热点模式时，也可以在 Web 页面上传 OTA 包。

## 接线说明

G1 和 G2 都是用的 ESP32，只是 G2 对 `RXD`、`TXD`、`GND`、`GPIO0` 做了调试触点，视频教程中也有示范。

### G1：ESP32 触点

可参照下方图片，需用到 **40、41、23 号触点**，`GND` 触碰外壳即可。

![G1 接线参考：ESP32-WROOM-32 针脚图](ESP32针脚.webp)

### G2：调试触点

可参照下方图片，直接连接调试点。

![G2 接线参考：主板调试触点标注](replication.jpg)

## 开发和构建

以下命令均在项目根目录执行。

### 1. 初始化环境

```sh
python3.14 -m venv .venv

.venv/bin/python -m pip install \
  --cache-dir .local/pip-cache \
  -r requirements-dev.txt

.venv/bin/python tools/init_secrets.py
```

### 2. 检查配置

将以下命令中的 `[device_name]` 替换为对应型号：

- `g1`
- `g2-pm2105`
- `g2-pm2005`
- `all`

默认使用 `devices/secrets.yaml`，接受参数--secrets指定另一份凭据：

```sh
.venv/bin/python tools/build.py [device_name] --config-only
```

### 3. 编译固件

```sh
.venv/bin/python tools/build.py [device_name]
```

默认使用 `devices/secrets.yaml`，接受参数--secrets指定另一份凭据：

```sh
.venv/bin/python tools/build.py [device_name] --secrets [].yaml
```

生成产物位于

```sh
devices/.local/build/daikin-[device_name]/build/daikin-*.firmware.*.factory.bin
devices/.local/build/daikin-[device_name]/build/daikin-*.firmware.*.ota.bin
```

### 4. 检查生成的镜像

```sh
.venv/bin/python tools/inspect_images.py \
  --build *.bin
```

## 文档与目录

| 目录或文件 | 作用 |
| --- | --- |
| `devices/` | 固件配置入口：`g1.yaml`、`g2-pm2005.yaml`、`g2-pm2105.yaml` |
| `packages/common.yaml` | ESP32 平台、固件版本、Wi-Fi、加密 API、OTA、日志等公共配置 |
| `packages/sensors.yaml` | CO₂、颗粒物、温湿度等公共传感器配置 |
| `packages/hardware/` | G1/G2 各自的 GPIO、总线及特有传感器配置 |
| `packages/optional/` | 指示灯、配网、物理按钮等功能包，由型号入口选择启用 |
| `components/` | 本项目维护的自定义组件，包括 CO₂、PM 协议适配、VOC 相对值、配网页面和 Wi-Fi 重置 |
| `partitions/` | 4 MB Flash 的双 OTA 分区表 |
| `tools/` | 凭据初始化、构建、镜像检查和 G1 OTA 工具 |
| `tests/` | Python 配置检查及 C++ 协议、状态机行为测试 |
| `docs/` | 维护说明 |
| `requirements-dev.*` | Python 开发依赖及固定版本清单 |

## 致谢

本项目的开发离不开社区公开的拆机教程、硬件资料和驱动研究。感谢以下作者、项目及其贡献者：

- [iMC（UID：2055231）](https://space.bilibili.com/2055231)：分享 [G1](https://www.bilibili.com/video/BV1Mk4y1n7Qx) 与 [G2](https://www.bilibili.com/video/BV1PY4y1y7sE/) 拆机与刷机视频，为了解设备结构和首次烧录提供了直观参考。
- [ESPHome](https://github.com/esphome/esphome)：提供本项目使用的固件框架、原生传感器组件、配网、加密 API 与 OTA 能力。
- [louliangsheng/daikin-air-sensor](https://github.com/louliangsheng/daikin-air-sensor)：分享大金空气传感器的硬件资料、ESPHome 配置与传感器驱动，为本项目梳理 G1/G2 引脚、协议及 G1 VOC 相对值的计算思路提供了重要参考。
- [phicomm-io/iotcloud-community-firmware](https://github.com/phicomm-io/iotcloud-community-firmware)：公开大金 G2 的协议解析、补偿研究、分区与原厂 OTA 资料，为本项目核对协议细节和升级边界提供了参考。
- [kugooer/daikin-bry88ab151k-esphome](https://github.com/kugooer/daikin-bry88ab151k-esphome)：分享 G2 的 ZE08C 甲醛模块协议分析、接线及构建记录，为辨别不同甲醛模块的协议差异提供了参考；本项目目前尚未适配甲醛模块。

同时，沿着 `daikin-air-sensor` 的[参考链接](https://github.com/louliangsheng/daikin-air-sensor/blob/47612dff5f75960c4cb5e9f49dcc556677573905/README.md#参考链接)，感谢更早分享驱动与资料的作者：

- [严泽远（nixieclock）](https://github.com/nixieclock)：上游注明的 PM2105 驱动头文件与传感器图片贡献者。
- [LeoDJ/ESPHome_Nodes](https://github.com/LeoDJ/ESPHome_Nodes)：上游引用的 CM1106 二氧化碳传感器驱动来源。
- [MiWyf/ze08-ch2o-esphome](https://github.com/miwyf/ze08-ch2o-esphome)：上游引用的 ZE08-CH2O 甲醛传感器驱动来源。

以上分别包含本项目直接参考的资料及上游引用的成果。相关代码与资料的版权及许可仍归各自权利人所有。

## 购买链接

如果不想自己动手刷机，也可购买我已经刷好的机器。闲鱼搜索[不知道这是用来干嘛的](https://m.tb.cn/h.jq2oS54)即可找到我。

## 许可证

本项目原创代码、配置、脚本与文档采用 **GNU General Public License v3.0 only（SPDX: `GPL-3.0-only`）**，完整条款见 [LICENSE](LICENSE)。

允许使用、修改和商用。分发受 GPL 约束的修改版或编译固件时，须依许可证保留版权及许可声明、标明修改，并向接收者提供符合 GPL 要求的完整对应源码。仅在自己设备上修改和使用，无须因此公开修改。

ESPHome 的 C++ 运行时代码为 GPLv3，Python 及其他部分为 MIT。

发布本项目固件时，应同时提供对应版本的项目源码、设备配置模板、依赖版本及必要的构建／安装说明，使接收者能够获得完整对应源码；不能只提供 `.bin` 或指向可变分支。

本项目为社区项目，与大金官方无隶属或背书关系。