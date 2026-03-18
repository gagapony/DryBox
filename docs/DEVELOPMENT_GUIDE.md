# Development Guide - Smart Drying Module
**智能烘干模组开发指南**

---

## 📋 目录

1. [开发环境配置](#开发环境配置)
2. [编译固件](#编译固件)
3. [WiFi/MQTT 配置](#wifimqtt-配置)
4. [烧录固件](#烧录固件)
5. [VS Code 工作流](#vs-code-工作流)
6. [项目结构](#项目结构)
7. [常见问题](#常见问题)

---

## 开发环境配置

### 1. 安装 VS Code

下载并安装 VS Code：https://code.visualstudio.com/

### 2. 安装 PlatformIO 插件

1. 打开 VS Code
2. 点击左侧扩展图标（方块图标）
3. 搜索 "PlatformIO"
4. 安装 "PlatformIO IDE" 插件
5. 重启 VS Code

### 3. 打开项目

1. VS Code → File → Open Folder
2. 选择 `/home/node/.openclaw/code/projects/smart-drying-module`
3. PlatformIO 会自动识别项目

### 4. 验证项目加载

左侧 PlatformIO 图标应该显示项目树：
```
smart-drying-module
├── .pio
├── include
├── lib
├── src
│   ├── ButtonDriver.cpp
│   ├── ButtonDriver.h
│   ├── config.h
│   ├── ControlSystem.cpp
│   ├── ControlSystem.h
│   ├── DisplayManager.cpp
│   ├── DisplayManager.h
│   ├── I2CDriver.cpp
│   ├── I2CDriver.h
│   ├── InputHandler.cpp
│   ├── InputHandler.h
│   ├── main.cpp
│   ├── NetworkManager.cpp
│   ├── NetworkManager.h
│   ├── PIDController.cpp
│   ├── PIDController.h
│   ├── PWMDriver.cpp
│   ├── PWMDriver.h
│   ├── SafetyGuard.cpp
│   ├── SafetyGuard.h
│   ├── SHT30Driver.cpp
│   └── SHT30Driver.h
├── test
└── platformio.ini
```

---

## 编译固件

### 方法 1：VS Code PlatformIO

1. 打开 VS Code
2. 底部状态栏选择 `esp32-c3` 环境
3. 点击左侧 PlatformIO 图标
4. 选择 `Build` (构建)
5. 等待编译完成（底部终端会显示进度）

### 方法 2：命令行编译

```bash
cd /home/node/.openclaw/code/projects/smart-drying-module
pio run
```

### 编译成功标志

成功编译后，输出文件位置：
```
.pio/build/esp32-c3/firmware.bin
.pio/build/esp32-c3/firmware.elf
```

### 编译失败

如果编译失败，检查：
1. 是否已安装 PlatformIO 插件
2. ESP32-C3 开发板是否正确
3. WiFi/MQTT 环境变量是否设置（见下节）

---

## WiFi/MQTT 配置

### 方式 1：VS Code 环境变量（推荐）

1. VS Code → File → Preferences → Settings
2. 搜索 "platformio.ini"
3. 找到 "PlatformIO: Build Flags" 配置
4. 添加以下内容：

```ini
[platformio]
build_flags =
    -DWIFI_SSID="你的WiFi名称"
    -DWIFI_PASSWORD="你的WiFi密码"
    -DMQTT_HOST="mqtt.example.com"
    -DMQTT_PORT="1883"
    -DMQTT_USER="用户名"
    -DMQTT_PASS="密码"
```

### 方式 2：platformio.ini 直接配置

编辑 `platformio.ini`：

```ini
[env:esp32-c3]
platform = espressif32
board = esp32-c3-devkitm-1
framework = arduino
monitor_speed = 115200

build_flags =
    -DWIFI_SSID="你的WiFi名称"
    -DWIFI_PASSWORD="你的WiFi密码"
    -DMQTT_HOST="mqtt.example.com"
    -DMQTT_PORT="1883"
    -DMQTT_USER="用户名"
    -DMQTT_PASS="密码"
```

### 方式 3：.pioenv 文件（推荐用于开发）

在项目根目录创建 `.pioenv` 文件：

```bash
# 文件名：.pioenv
WIFI_SSID=你的WiFi名称
WIFI_PASSWORD=你的WiFi密码
MQTT_HOST=mqtt.example.com
MQTT_PORT=1883
MQTT_USER=用户名
MQTT_PASS=密码
```

然后修改 `platformio.ini`：

```ini
[env:esp32-c3]
; ... 其他配置 ...

build_flags =
    -DWIFI_SSID="${sysenv.WIFI_SSID}"
    -DWIFI_PASSWORD="${sysenv.WIFI_PASSWORD}"
    -DMQTT_HOST="${sysenv.MQTT_HOST}"
    -DMQTT_PORT="${sysenv.MQTT_PORT}"
    -DMQTT_USER="${sysenv.MQTT_USER}"
    -DMQTT_PASS="${sysenv.MQTT_PASS}"
```

**注意：** `.pioenv` 文件添加到 `.gitignore`（不提交到版本控制）

### MQTT 配置说明

| 参数 | 说明 | 示例 |
|------|------|------|
| MQTT_HOST | MQTT Broker 地址 | `192.168.1.100` 或 `mqtt.example.com` |
| MQTT_PORT | MQTT 端口 | `1883` (标准) 或 `8883` (TLS) |
| MQTT_USER | MQTT 用户名 | `homeassistant` 或 `admin` |
| MQTT_PASS | MQTT 密码 | `yourpassword` |

### WiFi 配置说明

| 参数 | 说明 | 示例 |
|------|------|------|
| WIFI_SSID | WiFi 网络名称 | `MyHomeWiFi` |
| WIFI_PASSWORD | WiFi 密码 | `mypassword123` |

---

## 烧录固件

### 准备硬件

1. ESP32-C3 开发板
2. USB 数据线（Type-C 或 Micro-USB，取决于开发板）
3. 连接到电脑

### 方法 1：VS Code PlatformIO

1. 点击左侧 PlatformIO 图标
2. 选择 `Upload` (上传)
3. 等待上传完成

### 方法 2：命令行上传

```bash
cd /home/node/.openclaw/code/projects/smart-drying-module
pio run --target upload
```

### 上传成功标志

成功上传后，底部终端显示：
```
Writing at 0x00001000... (100%)
Wrote 73728 bytes (71972 compressed) at 0x00001000 in 0.74 seconds

Leaving...
Hard resetting via RTS pin...
```

### 查看串口输出

1. 点击左侧 PlatformIO 图标
2. 选择 `Serial Monitor` (串口监视器)
3. 选择波特率 `115200`
4. 查看启动日志

---

## VS Code 工作流

### 1. 打开工作区

```bash
code /home/node/.openclaw/code/projects/smart-drying-module
```

### 2. 推荐插件

| 插件名 | 用途 |
|---------|------|
| PlatformIO IDE | PlatformIO 开发环境 |
| C/C++ | C/C++ 代码高亮和补全 |
| Better C++ Syntax | 改进的语法高亮 |
| TODO Highlight | 高亮 TODO/FIXME 注释 |

### 3. 常用快捷键

| 快捷键 | 功能 |
|---------|------|
| `Ctrl+Shift+B` | 编译项目 |
| `Ctrl+Shift+U` | 上传固件 |
| `Ctrl+Shift+M` | 打开串口监视器 |
| `F12` | 跳转到定义 |
| `Ctrl+Shift+F` | 全局搜索 |
| `Ctrl+P` | 快速打开文件 |

### 4. 推荐工作流

```
修改代码 → 保存 → 编译 (Ctrl+Shift+B) → 检查错误
         ↓
    错误？ → 修复 → 重新编译
         ↓
    成功？ → 上传 (Ctrl+Shift+U) → 打开串口监视器 → 测试
         ↓
    Bug？ → 修复 → 重新编译
```

### 5. 调试配置

**串口监视器设置：**
- 波特率：`115200`
- 行结束：`LF` (Line Feed)
- 自动滚动：开启
- 时间戳：关闭（代码中已有时间戳）

---

## 项目结构

```
smart-drying-module/
├── src/                          # 源代码
│   ├── config.h                  # 配置常量 (98 个)
│   ├── ButtonDriver.h/.cpp       # 按键驱动
│   ├── ControlSystem.h/.cpp       # 主控制系统
│   ├── DisplayManager.h/.cpp      # OLED 显示管理
│   ├── I2CDriver.h/.cpp          # I2C 总线驱动
│   ├── InputHandler.h/.cpp       # 输入事件处理
│   ├── NetworkManager.h/.cpp      # 网络/MQTT 管理
│   ├── PIDController.h/.cpp        # PID 控制算法
│   ├── PWMDriver.h/.cpp           # PWM 驱动
│   ├── SafetyGuard.h/.cpp         # 安全保护
│   ├── SHT30Driver.h/.cpp        # 温湿度传感器
│   └── main.cpp                   # 主入口
├── include/                      # 头文件目录（可选）
├── lib/                          # 库文件（PlatformIO 自动下载）
├── test/                         # 测试代码（可选）
├── .pio/                         # PlatformIO 构建输出
├── .pioenv                      # WiFi/MQTT 环境变量（推荐创建）
├── platformio.ini                 # PlatformIO 配置
├── REQUIREMENTS.md               # 需求文档
├── PLAN.md                        # 实现计划
├── DEVELOPMENT_GUIDE.md          # 本文档
└── .gitignore                   # Git 忽略文件
```

---

## 常见问题

### Q1: 编译时找不到 WiFi/MQTT 变量

**问题：**
```
error: 'WIFI_SSID' was not declared in this scope
```

**解决：**
确保 WiFi/MQTT 环境变量已设置（见 WiFi/MQTT 配置节）

---

### Q2: 上传失败 - "A fatal error occurred: Failed to connect to ESP32"

**问题：** USB 驱动未安装或端口占用

**解决：**
1. 安装 CP2102 驱动：https://www.silabs.com/developers/usb-to-uart
2. 检查 USB 端口是否被其他程序占用
3. 尝试更换 USB 线缆或 USB 端口

---

### Q3: 串口监视器显示乱码

**问题：** 波特率不匹配

**解决：**
确保串口监视器波特率设置为 `115200`

---

### Q4: WiFi 无法连接

**问题：** SSID 或密码错误，或 2.4GHz/5GHz 不匹配

**解决：**
1. 检查 WiFi SSID 和密码是否正确
2. ESP32-C3 只支持 2.4GHz WiFi
3. 检查 WiFi 路由器是否限制设备数量

---

### Q5: MQTT 无法连接

**问题：** MQTT Broker 地址、端口、用户名或密码错误

**解决：**
1. 使用 MQTT Explorer 验证连接：https://mqtt-explorer.com/
2. 检查 MQTT Broker 是否允许外部连接
3. 检查防火墙是否阻止 MQTT 端口（1883）

---

### Q6: Home Assistant 无法发现设备

**问题：** MQTT Discovery 消息未发送或格式错误

**解决：**
1. 检查串口输出是否有错误日志
2. 确认 MQTT 已连接（串口显示 "MQTT: Connected"）
3. 确认 Discovery Topic 正确：
   ```
   homeassistant/climate/smart-drying-{device_id}/config
   ```

---

### Q7: 按键无反应

**问题：** 按键接线错误或上拉电阻未启用

**解决：**
1. 检查按键接线是否正确（GPIO 3/4/5）
2. 确认 `INPUT_PULLUP` 已启用（代码中已设置）
3. 检查按键是否正常工作（用万用表测量）

---

### Q8: OLED 显示屏不亮

**问题：** I2C 接线错误或地址不匹配

**解决：**
1. 检查 I2C 接线（SDA=GPIO8, SCL=GPIO9）
2. 用 I2C 扫描工具检查设备地址
3. 确认 OLED 地址为 `0x3C`（代码中已设置）

---

## 配置文件清单

### 必需配置文件

| 文件 | 作用 | 是否必需 |
|------|------|---------|
| `.pioenv` | WiFi/MQTT 环境变量 | **是**（推荐）|
| `platformio.ini` | PlatformIO 配置 | **是** |
| `src/config.h` | 硬件和软件常量 | **是** |

### 可选配置文件

| 文件 | 作用 | 是否必需 |
|------|------|---------|
| `.vscode/settings.json` | VS Code 用户设置 | 否（默认即可）|
| `.vscode/launch.json` | 调试配置 | 否（可选）|

---

## 快速开始

### 第一次编译和上传

```bash
# 1. 创建 .pioenv 文件
cat > .pioenv << 'EOF'
WIFI_SSID=你的WiFi名称
WIFI_PASSWORD=你的WiFi密码
MQTT_HOST=mqtt.example.com
MQTT_PORT=1883
MQTT_USER=用户名
MQTT_PASS=密码
EOF

# 2. 编译固件
pio run

# 3. 上传固件
pio run --target upload

# 4. 打开串口监视器
pio device monitor
```

### VS Code 快速开始

1. 打开 VS Code
2. File → Open Folder → 选择项目目录
3. 等待 PlatformIO 加载完成
4. 创建 `.pioenv` 文件（见上）
5. Ctrl+Shift+B 编译
6. Ctrl+Shift+U 上传
7. Ctrl+Shift+M 打开串口监视器

---

## 支持资源

### 文档
- [PlatformIO 官方文档](https://docs.platformio.org/)
- [ESP32-C3 技术规格](https://www.espressif.com/sites/default/files/_static/documentation/esp32-c3_datasheet_en.pdf)
- [Home Assistant MQTT 集成](https://www.home-assistant.io/docs/mqtt/discovery/)

### 社区
- [PlatformIO 论坛](https://community.platformio.org/)
- [ESP32 论坛](https://esp32.com/)
- [Home Assistant 社区](https://community.home-assistant.io/)

---

**文档版本：** 1.0  
**最后更新：** 2026-03-12  
**状态：** ✅ 完成并测试
