# pioenv 文件使用指南

**问题：** `.pioenv.example` 文件和代码版本匹配

---

## 快速答案

### ❌ 错误理解
重命名 `.pioenv.example` 为 `.pioenv` 就可以直接使用

### ✅ 正确理解
需要手动复制 `.pioenv.example` 为 `.pioenv`，然后修改配置

---

## 为什么不能直接重命名？

### 代码实现分析

从 `extra_script.py` 可以看到，系统**硬编码**读取 `.pioenv` 文件：

```python
def load_env_file():
    """Load environment variables from .pioenv file"""
    env_file = Path(".pioenv")  # 硬编码文件名
    if env_file.exists():
        with open(env_file, 'r') as f:
            for line in f:
                line = line.strip()
                if line and not line.startswith('#'):
                    key, value = line.split('=', 1)
                    env.Append(CPPDEFINES=[f"{key}=\"{value}\""])
```

**关键点：**
- 文件名是硬编码的 `".pioenv"`
- 不会读取 `.pioenv.example`
- 不会自动查找 `.pioenv.*` 文件

---

## 正确使用方式

### 步骤 1：复制模板文件

```bash
cp .pioenv.example .pioenv
```

### 步骤 2：编辑 `.pioenv` 文件

```bash
nano .pioenv
# 或使用其他编辑器
vim .pioenv
code .pioenv
```

### 步骤 3：修改配置

```bash
# WiFi Configuration
WIFI_SSID=你的WiFi名称
WIFI_PASSWORD=你的WiFi密码

# MQTT Configuration
MQTT_HOST=mqtt.example.com
MQTT_PORT=1883
MQTT_USER=homeassistant
MQTT_PASS=yourpassword
```

### 步骤 4：重新编译项目

```bash
pio run
```

---

## 文件说明

### `.pioenv.example`（模板文件）

**用途：** 提供配置模板
**状态：** 已提交到版本控制
**内容：**
```ini
# WiFi Configuration
WIFI_SSID=你的WiFi名称
WIFI_PASSWORD=你的WiFi密码

# MQTT Configuration
MQTT_HOST=mqtt.example.com
MQTT_PORT=1883
MQTT_USER=homeassistant
MQTT_PASS=yourpassword
```

---

### `.pioenv`（实际配置文件）

**用途：** 存储实际的 WiFi 和 MQTT 配置
**状态：** 已被 `.gitignore` 忽略，**不会**提交到版本控制
**原因：** 保护敏感信息（WiFi 密码、MQTT 密码）

---

### `.gitignore` 配置

```gitignore
# PlatformIO environment files
.pioenv
.pioenv.*
```

**注意：**
- `.pioenv` 已被忽略
- `.pioenv.example` **不会被**忽略（因为它是模板）

---

## 常见问题

### Q1：为什么不直接重命名 `.pioenv.example`？

**A：** 虽然技术上可以重命名使用，但建议复制的原因：
1. **保留模板**：`.pioenv.example` 应该作为模板保留，方便后续使用
2. **版本控制**：`.pioenv` 被忽略，不会泄露敏感信息
3. **多环境支持**：可以为不同环境创建不同的配置文件

---

### Q2：我可以创建多个配置文件吗？

**A：** 可以，但需要修改 `extra_script.py`

#### 方法 1：手动切换（推荐）

创建多个配置文件：
```bash
.pioenv.home      # 家里的配置
.pioenv.lab       # 实验室的配置
.pioenv.office    # 办公室的配置
```

使用时复制需要的配置：
```bash
# 家里使用
cp .pioenv.home .pioenv
pio run

# 实验室使用
cp .pioenv.lab .pioenv
pio run
```

---

#### 方法 2：修改 extra_script.py 支持环境变量

修改 `extra_script.py`：

```python
def load_env_file():
    """Load environment variables from .pioenv file (or .pioenv.${PIOTEST})"""
    # Check for environment-specific file first
    env_name = os.environ.get('PIOTEST', '')
    if env_name:
        env_file = Path(f".pioenv.{env_name}")
        if not env_file.exists():
            env_file = Path(".pioenv")
    else:
        env_file = Path(".pioenv")

    if env_file.exists():
        with open(env_file, 'r') as f:
            for line in f:
                line = line.strip()
                if line and not line.startswith('#'):
                    key, value = line.split('=', 1)
                    env.Append(CPPDEFINES=[f"{key}=\"{value}\""])
```

使用方式：
```bash
# 家里使用
PIOTEST=home pio run

# 实验室使用
PIOTEST=lab pio run

# 默认使用 .pioenv
pio run
```

---

### Q3：为什么 `.pioenv` 在 `.gitignore` 中？

**A：** 保护敏感信息

**`.pioenv` 包含的敏感信息：**
- WiFi SSID（网络标识）
- WiFi 密码（明文）
- MQTT 用户名
- MQTT 密码（明文）

**如果不忽略 `.pioenv`，这些敏感信息会被提交到 Git 仓库，存在安全风险。**

---

### Q4：如何检查配置是否生效？

**A：** 查看编译输出

```bash
pio run
```

在编译输出中查找 `-D` 定义：

```bash
... -DWIFI_SSID=\"MyWiFi\" -DWIFI_PASSWORD=\"MyPassword\" ...
```

如果看到这些定义，说明配置已生效。

---

### Q5：配置修改后需要重新编译吗？

**A：** 是的，每次修改 `.pioenv` 后都需要重新编译：

```bash
pio run
```

PlatformIO 会检测到 `.pioenv` 文件的变化，并自动重新编译。

---

### Q6：如何验证 MQTT 连接配置？

**A：** 查看串口日志

```bash
pio device monitor
```

查找以下日志：
```
[HH:MM:SS] WiFi connected to MyWiFi
[HH:MM:SS] MQTT connected to mqtt.example.com
```

如果看到这些日志，说明 MQTT 配置正确。

---

## 配置变量说明

### WiFi 配置

| 变量 | 说明 | 示例 |
|------|------|------|
| `WIFI_SSID` | WiFi 网络名称 | `MyWiFiNetwork` |
| `WIFI_PASSWORD` | WiFi 密码 | `MyWiFiPassword` |

**注意：**
- WiFi SSID 不能包含特殊字符
- WiFi 密码可以包含特殊字符，但需要用引号包裹

---

### MQTT 配置

| 变量 | 说明 | 示例 |
|------|------|------|
| `MQTT_HOST` | MQTT 服务器地址 | `mqtt.example.com` 或 `192.168.1.100` |
| `MQTT_PORT` | MQTT 服务器端口 | `1883`（默认）或 `8883`（SSL） |
| `MQTT_USER` | MQTT 用户名 | `homeassistant` |
| `MQTT_PASS` | MQTT 密码 | `yourpassword` |

**注意：**
- `MQTT_HOST` 可以是域名或 IP 地址
- `MQTT_PORT` 通常为 1883（未加密）或 8883（SSL）
- Home Assistant MQTT 通常使用 `homeassistant` 作为用户名

---

## 完整示例

### 示例 1：家庭 WiFi + Home Assistant MQTT

```ini
# WiFi Configuration
WIFI_SSID=HomeNetwork
WIFI_PASSWORD=MyHomeWiFiPassword123

# MQTT Configuration
MQTT_HOME=192.168.1.100
MQTT_PORT=1883
MQTT_USER=homeassistant
MQTT_PASS=ha_mqtt_password_secure
```

---

### 示例 2：实验室 WiFi + 测试 MQTT

```ini
# WiFi Configuration
WIFI_SSID=LabWiFi
WIFI_PASSWORD=LabWiFiPassword456

# MQTT Configuration
MQTT_HOST=mqtt.lab.example.com
MQTT_PORT=1883
MQTT_USER=testuser
MQTT_PASS=testpassword
```

---

### 示例 3：热点 WiFi + 无 MQTT（仅本地模式）

```ini
# WiFi Configuration
WIFI_SSID=MyHotspot
WIFI_PASSWORD=HotspotPassword789

# MQTT Configuration (leave empty to disable)
MQTT_HOST=
MQTT_PORT=1883
MQTT_USER=
MQTT_PASS=
```

---

## 故障排查

### 问题 1：WiFi 连接失败

**检查步骤：**
1. 验证 WiFi SSID 和密码是否正确
2. 确认 WiFi 信号强度足够
3. 查看串口日志：`pio device monitor`

**日志示例：**
```
[HH:MM:SS] WiFi connecting to MyWiFi...
[HH:MM:SS] WiFi connection failed, retrying...
```

---

### 问题 2：MQTT 连接失败

**检查步骤：**
1. 验证 MQTT_HOST 和 MQTT_PORT 是否正确
2. 确认 MQTT 用户名和密码是否正确
3. 确认 MQTT 服务器是否在线
4. 查看串口日志

**日志示例：**
```
[HH:MM:SS] WiFi connected to MyWiFi
[HH:MM:SS] MQTT connecting to mqtt.example.com...
[HH:MM:SS] MQTT connection failed, retrying...
```

---

### 问题 3：配置不生效

**检查步骤：**
1. 确认文件名是 `.pioenv`（不是 `.pioenv.example`）
2. 确认 `.pioenv` 文件存在
3. 查看编译输出，查找 `-D` 定义
4. 清理缓存后重新编译：

```bash
pio run --target clean
pio run
```

---

## 最佳实践

### 1. 不要修改 `.pioenv.example`

`.pioenv.example` 是模板，应该保持原样。

### 2. 定期更新模板

如果代码中新增了配置变量，需要更新 `.pioenv.example`。

### 3. 使用环境变量管理敏感信息

如果不想在 `.pioenv` 中存储明文密码，可以使用环境变量：

修改 `extra_script.py`：

```python
def load_env_file():
    """Load environment variables from .pioenv file or system environment"""
    # Check system environment first
    wifi_ssid = os.environ.get('WIFI_SSID')
    if wifi_ssid:
        env.Append(CPPDEFINES=[f"WIFI_SSID=\"{wifi_ssid}\""])
    # ... other variables
```

使用方式：
```bash
WIFI_SSID=MyWiFi WIFI_PASSWORD=MyPassword pio run
```

---

### 4. 使用版本控制管理模板

`.pioenv.example` 应该提交到版本控制，而 `.pioenv` 应该被忽略。

---

## 总结

| 项目 | 说明 |
|------|------|
| **模板文件** | `.pioenv.example`（已提交到 Git） |
| **配置文件** | `.pioenv`（已忽略，不提交） |
| **正确操作** | 复制模板为配置，然后修改配置 |
| **错误操作** | 重命名模板（会丢失模板） |
| **配置生效** | 修改后需要重新编译 |
| **验证方式** | 查看编译输出中的 `-D` 定义 |

---

**下一步：**
1. 复制 `.pioenv.example` 为 `.pioenv`
2. 修改 WiFi 和 MQTT 配置
3. 运行 `pio run` 编译
4. 运行 `pio device monitor` 查看日志

如有问题，请参考故障排查部分或联系开发团队。
