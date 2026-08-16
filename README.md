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

## 常见问题 (FAQ)

**Q: 设备上电后找不到 `ESP32-CAM` 热点？**

- 确认供电充足：OV2640 拍照瞬间电流峰值可达 500mA 以上，USB 数据口供电可能不足，建议使用 5V/1A 以上的充电器或独立电源
- 上电后等待 3–5 秒，热点创建需要时间
- 观察串口日志（`idf.py monitor`），确认是否出现 `[1/3] Init WiFi AP OK` 日志

**Q: 连上热点但打不开 http://192.168.4.1？**

- 确认手机/电脑没有开启"自动切换网络"（如 iOS 的"无线局域网"自动跳转蜂窝数据）
- 确认连接的是 `ESP32-CAM` 热点而不是其它同名 WiFi
- 浏览器地址栏输入完整地址 `http://192.168.4.1`，不要省略协议头

**Q: 画面卡顿、延迟高？**

- 推流默认 QVGA (320×240)，属于正常水平；局域网信号差或距离远会导致卡顿，靠近设备再试
- 若需更高流畅度，可在 `main.c` 的 `camera_init()` 中调整 `set_framesize` 与 `set_quality`（quality 数值越小画质越高、帧率越低）

**Q: 拍照黑屏 / 画面全黑？**

- 检查摄像头 FPC 排线是否插紧、方向是否正确（金属触点朝内）
- 确认 `camera_config.h` 引脚定义与你的模块一致（本仓库按 FREENOVE ESP32-S3 WROOM N16R8 配置）

**Q: Python 脚本提示无法连接？**

- 确保电脑 WiFi 已连接到 `ESP32-CAM` 热点
- 首次运行先 `pip install opencv-python`
- 若修改过设备 IP，用 `python capture_viewfinder.py <IP>` 指定

**Q: 如何修改 WiFi 名称和密码？**

修改 `main/main.c` 顶部的宏定义后重新编译烧录：

```c
#define WIFI_AP_SSID  "ESP32-CAM"
#define WIFI_AP_PASS  "12345678"
```

---

## 安全提示

- 默认密码 `12345678` 仅用于演示，**公共场合务必修改**（见上方 FAQ 修改方法）
- 热点为纯 AP 模式，摄像头画面仅对连接该热点的设备可见，不经过互联网
- 画面传输未加密，请勿在敏感环境中使用

---

## License

MIT
