# doit-pai 拍学机

doit-pai 拍学机是一款基于 ESP32-S3 的学习设备。联网并激活小智服务后，你可以拍下想了解的事物，再用语音提问，比如「这是什么植物？它的叶子为什么这么厚？」

本仓库包含拍学机固件和 SDL 桌面模拟器。两者共用同一套 LVGL 界面，你可以先在电脑上调试界面，再将固件烧录到拍学机上。

- `esp32/`：ESP-IDF 固件主工程。
- `esp32/firmware/`：板级实现和公共资源。
- `sdl_port_lvgl_v9_camera2/src/app/`：固件与模拟器共用的界面代码。

克隆后无需初始化子模块。请保留两个顶层目录的相对位置，以便固件构建时找到共用代码。

## 获取源码

```sh
git clone https://github.com/doit-open-org/doit-pai.git
cd doit-pai
```

## 编译 ESP32-S3 固件

从本仓库根目录开始，加载 ESP-IDF 5.5.4 环境。首次构建需要下载组件。以下板型使用 ESP32-S3、16 MB Flash，LCD CS 为 GPIO39；烧录前请核对硬件。其他板型见 `esp32/firmware/zuowei_v2/`，切换时使用干净的构建目录和对应的 sdkconfig。

```sh
source ~/esp/esp-idf/esp-idf-v5.5.4/export.sh  # 按实际安装路径修改
idf.py --version
cd esp32
BOARD=firmware/zuowei_v2/mz42-djxj-s3/zuowei-gen5-music-cs/boards.cfg
idf.py @"$BOARD" build
```

请先安装 ESP-IDF 5.5.4 及 ESP32-S3 工具链。以上示例适用于 Linux 的 Bash 或 Zsh。编译成功后，`build/flash_args` 列出所有镜像及其烧录地址。切换板型前先备份并移走 `sdkconfig`，再换用新的构建目录，以免旧配置覆盖板型默认值。

## 烧录与查看日志

使用支持数据传输的 USB 线连接开发板。在上一步的终端中继续操作，保持当前目录为 `esp32/`。本示例板型使用 USB Serial/JTAG 控制台。拔插对比设备列表，将 `PORT` 改为实际端口。

```sh
ls /dev | grep -E '^tty(ACM|USB)'
PORT=/dev/ttyACM0
idf.py @"$BOARD" -p "$PORT" flash monitor
```

- 首次烧录使用 `flash`，不要只写入 `xiaozhi.bin`。完整烧录还包括引导程序、分区表、OTA 初始数据和 `generated_assets.bin` 资源分区。烧录前请备份设备中的重要数据。
- 若卡在 `Connecting...`，可按住 BOOT，短按并松开 RESET/EN，再松开 BOOT。重新确认串口号后重试。若板子未自动启动，短按 RESET/EN。
- 按 `Ctrl+]` 退出监视器。只查看日志可执行 `idf.py @"$BOARD" -p "$PORT" monitor`。若端口被占用，先关闭其他串口程序。

## 编译桌面模拟器

桌面模拟器使用 CMake、Ninja、C/C++ 编译器、Python venv、pip 和 SDL 所需的系统开发包。首次配置 LVGL 会安装 pcpp。从仓库根目录执行：

```sh
cd sdl_port_lvgl_v9_camera2
cmake -S . -B build/Debug -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build build/Debug -j 6
./build/Debug/bin/main
```

桌面版内置 SDL `0e50195d3790184b2c9f38d441de0693b14229db` 和 LVGL `85aa60d18b3d5e5588d7b247abf90198f07c8a63` 的源码。固件使用 ESP-IDF 组件管理器提供的 LVGL，不要混用两套头文件。

## 功能与数据

- 硬件：摄像头 DVP/SCCB、SPI 屏幕、SDMMC 单线 TF 卡、USB MSC、UART 语音芯片和 4G 模组、ADC 按键及电量检测。具体引脚以板型配置为准。
- 保留小智激活、OTA、语音、视觉问答和 MCP。设备可通过 Wi-Fi 或支持的 4G 模组联网，按服务端配置使用 WebSocket 或 MQTT/UDP。激活和联网可能传输设备标识；语音交互和识图会向配置的服务发送音频或图片。请在使用前确认服务端和隐私设置。
- 板型名称保持兼容。即使名称带 music，也只保留本地播放，未包含私有在线音乐、独立设备上报或远程简繁转换。自定义 OTA 和 VB6824 网页升级默认关闭。

## 发布前检查

此快照尚未完成授权审核。`esp32/LICENSE` 是原主工程的 MIT 声明，不代表整个仓库统一采用 MIT。请保留各组件的许可证和版权声明，核查 `sdl_port_lvgl_v9_camera2/src/app/utils/page_manager/LICENSE`（GPLv3）、`esp32/components/vb6824/libs/` 预编译库、字体、图像、音效和其他第三方资源的再分发权限及相互兼容性。未获授权的部分需移除或替换。

首次发布应使用新的空远端，不要导入旧分支、标签、发布包、设备日志或分区镜像。提交前审查暂存文件并扫描密钥，推送前再次扫描所有待推送提交。不要把服务端共享密钥编入固件。
