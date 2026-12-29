# ESP32-S3 相机固件

请保留仓库中的并列目录结构。板型名沿用硬件型号，公开版不含私有在线音乐或设备上报服务。

## 编译

使用 ESP-IDF v5.5.4 和 ESP32-S3 工具链。首次配置环境时参照 [Espressif 安装指南](https://docs.espressif.com/projects/esp-idf/en/v5.5.4/esp32s3/get-started/index.html)。

在主工程根目录加载 ESP-IDF 环境并编译。首次编译会按 `boards.cfg` 指定的板级默认值生成 `sdkconfig`。如果当前目录已有其他板型生成的 `sdkconfig`，请在干净的检出目录编译。

```bash
source /path/to/esp-idf-v5.5.4/export.sh
idf.py @firmware/zuowei_v2/mz42-djxj-s3/zuowei-gen5-music-cs/boards.cfg build
```

## 烧录与串口监视

通过 USB 连接开发板，将 `/dev/ttyACM0` 换成实际串口。在主工程根目录执行以下命令烧录并打开串口监视器，按 `Ctrl+]` 退出。

```bash
idf.py @firmware/zuowei_v2/mz42-djxj-s3/zuowei-gen5-music-cs/boards.cfg -p /dev/ttyACM0 flash monitor
```
