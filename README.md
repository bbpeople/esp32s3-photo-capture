# ESP32-S3 拍照取景器

基于 **ESP32-S3 + OV2640** 的 WiFi 实时取景与拍照工具。设备启动后创建一个 WiFi 热点，通过浏览器即可实时预览画面并一键拍照下载。

---

## 功能特性

- **WiFi 热点模式** — 设备上电即创建 `ESP32-CAM` 热点，无需路由器
- **MJPEG 实时推流** — 浏览器实时查看摄像头画面，低延迟
- **一键拍照下载** — 点击 Web 页面按钮即可拍照并自动下载到电脑/手机
- **PC 端取景器脚本** — 附带 Python 脚本，支持键盘空格拍照、本地保存
- **JPEG 硬编码** — 摄像头直接输出 JPEG，无需 RGB 转换，省内存
- **PSRAM 支持** — 利用 8MB PSRAM 缓存帧数据，推流稳定

---

## 硬件要求

| 组件 | 型号 |
|------|------|
| 主控 | ESP32-S3 WROOM (N16R8) |
| 摄像头 | OV2640 (FPC 24-pin 排线接口) |
| 闪存 | 16MB |
| PSRAM | 8MB (Octal PSRAM, 80MHz) |

> 推荐使用 **FREENOVE ESP32-S3 WROOM N16R8 + OV2640** 套装。

### 引脚连接

| 摄像头引脚 | GPIO |
|-----------|------|
| XCLK | GPIO15 |
| SIOD (I2C 数据) | GPIO4 |
| SIOC (I2C 时钟) | GPIO5 |
| Y9 (D7) | GPIO16 |
| Y8 (D6) | GPIO17 |
| Y7 (D5) | GPIO18 |
| Y6 (D4) | GPIO12 |
| Y5 (D3) | GPIO10 |
| Y4 (D2) | GPIO8 |
| Y3 (D1) | GPIO9 |
| Y2 (D0) | GPIO11 |
| VSYNC | GPIO6 |
| HREF | GPIO7 |
| PCLK | GPIO13 |
| PWDN | 未接 (-1) |
| RESET | 未接 (-1) |

---

## 环境准备

1. 安装 [ESP-IDF](https://docs.espressif.com/projects/esp-idf/en/latest/esp32s3/get-started/) v5.4 或更高版本
2. 设置 IDF 环境变量：

```powershell
$env:IDF_PATH = "你的 ESP-IDF 安装路径"
```

3. 克隆本仓库：

```bash
git clone https://github.com/bbpeople/esp32s3-photo-capture.git
cd esp32s3-photo-capture
```

---

## 编译与烧录

### 1. 配置目标芯片

```bash
idf.py set-target esp32s3
```

### 2. 编译

```bash
idf.py build
```

### 3. 烧录

```bash
idf.py -p COM端口 flash
```

> 将 `COM端口` 替换为实际串口号（Windows 如 `COM3`，Linux/macOS 如 `/dev/ttyUSB0`）。

### 4. 查看日志（可选）

```bash
idf.py -p COM端口 monitor
```

按 `Ctrl+]` 退出监控。

---

## 使用说明

### 1. 连接设备 WiFi

设备启动后，用手机或电脑连接 WiFi：

- **SSID**: `ESP32-CAM`
- **密码**: `12345678`

### 2. 浏览器操作

打开浏览器访问 **http://192.168.4.1**，页面功能：

- 实时取景画面（MJPEG 推流）
- 点击 **Photo** 按钮 — 拍照并自动下载 JPEG 图片
- 点击 **Reconnect** — 断流时重新连接

### 3. PC 取景器脚本（可选）

确保电脑已连接 `ESP32-CAM` WiFi，安装依赖后运行：

```bash
pip install opencv-python
python capture_viewfinder.py
```

操作方式：

| 按键 | 功能 |
|------|------|
| `空格键` | 拍照并保存到 `picture/` 目录 |
| `ESC` | 退出 |

保存的照片按序号自动命名（`1.jpg`、`2.jpg`、...），存在 `picture/` 文件夹中。

---

## 项目结构

```
esp32s3-photo-capture/
├── main/
│   ├── main.c              # 主程序：WiFi AP、HTTP 服务器、推流与拍照
│   ├── camera_config.h     # OV2640 摄像头引脚配置
│   └── CMakeLists.txt      # 组件编译配置
├── managed_components/     # ESP 托管组件（esp32-camera, esp_jpeg）
├── capture_viewfinder.py   # PC 端 Python 取景器脚本
├── CMakeLists.txt          # 顶层工程文件
├── sdkconfig.defaults      # 默认 sdkconfig（16MB Flash, Octal PSRAM）
└── dependencies.lock       # 组件依赖锁定
```

---

## 技术要点

- **分辨率**: 推流 QVGA (320×240)，拍照 SVGA (800×600)
- **帧缓冲**: 3 个 DMA 帧缓冲，存储在 PSRAM 中
- **JPEG 质量**: 12（0–63，数值越小质量越高）
- **XCLK 频率**: 10MHz（降频以减小电流冲击）

---

## License

MIT
