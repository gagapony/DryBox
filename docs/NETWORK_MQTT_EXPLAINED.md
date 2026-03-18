# NetworkManager 和 MQTT/Home Assistant 详解

## 概述

本文档详细讲解 `NetworkManager` 类的工作原理，以及 MQTT 和 Home Assistant (HA) 的集成机制。

---

## 一、初始化阶段（`setup()` 调用 `NetworkManager::init()`）

### 1.1 生成设备 ID

```cpp
void NetworkManager::init() {
    getDeviceID();  // 从 MAC 地址生成唯一 ID
    initWiFi();
    initMQTT();
}
```

```cpp
String NetworkManager::getDeviceID() {
    if (deviceID.length() == 0) {
        String mac = WiFi.macAddress();  // 例如 "AA:BB:CC:DD:EE:FF"
        // 去掉冒号，转大写
        // deviceID = "AABBCCDDEEFF"
    }
    return deviceID;
}
```

**为什么要 Device ID？**
- MQTT 主题里需要标识不同设备
- HA Discovery 需要唯一标识符
- 例子：`smart-drying/AABBCCDDEEFF/state`

---

### 1.2 初始化 WiFi

```cpp
void NetworkManager::initWiFi() {
    WiFi.mode(WIFI_STA);  // 站点模式（连接路由器）
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
}
```

**`WIFI_STA` 是什么？**
- WiFi 模式有两种：
  - `WIFI_STA`：站点模式，连接到路由器（像手机连接 WiFi）
  - `WIFI_AP`：接入点模式，其他设备连接它（像开热点）
- ESP32-C3 需要连接你的路由器上网，所以用 `STA`

---

### 1.3 初始化 MQTT

```cpp
void NetworkManager::initMQTT() {
    // 配置 broker 地址和端口
    mqttClient.setServer(MQTT_HOST, 1883);
    // 设置回调函数（收到消息时调用）
    mqttClient.setCallback(mqttCallback);
}
```

**MQTT 是什么？**
- 轻量级消息协议（比 HTTP 简单很多）
- 基于发布/订阅模型
- **Broker**：消息中转服务器（像邮局）
- **Topic**：消息主题（像收件人地址）
- **Payload**：消息内容（像信件内容）

**示例：**
```
主题: smart-drying/AABBCCDDEEFF/command
内容: {"power":"ON"}
```

**为什么设置回调？**
- 收到消息时自动调用 `mqttCallback()`
- 不用轮询（主动询问），被动等待即可

---

## 二、运行时阶段（`taskNetwork()` 每周期调用 `update()`）

### 2.1 检查 WiFi 状态

```cpp
void NetworkManager::update() {
    updateWiFi();   // 检查 WiFi
    updateMQTT();   // 检查 MQTT
}

void updateWiFi() {
    if (WiFi.status() == WL_CONNECTED) {
        status = NET_CONNECTED;
        return;  // 已连接，什么都不做
    }

    // 每 10 秒尝试重连
    if (now - lastWiFiReconnectAttempt >= 10000) {
        lastWiFiReconnectAttempt = now;
        WiFi.reconnect();  // 重连
    }
}
```

**WiFi 断线重连策略：**
- 不是立即重连（会浪费资源）
- 等待 10 秒再试（`WIFI_RECONNECT_INTERVAL_MS`）
- ESP32-C3 的 WiFi 库会自动处理底层细节

---

### 2.2 检查 MQTT 状态

```cpp
void updateMQTT() {
    // WiFi 没连上，MQTT 也不用管
    if (!isConnected()) {
        return;
    }

    // MQTT 断线了，尝试重连
    if (!mqttClient.connected()) {
        connectMQTT();
    }

    // 必须调用 loop()，处理接收的消息
    mqttClient.loop();

    // 每 60 秒发送一次心跳
    if (now - lastHeartbeatPublish >= 60000) {
        publishAvailability(true);
    }
}
```

**`mqttClient.loop()` 是什么？**
- PubSubClient 库要求每周期调用一次
- 处理：
  - 接收消息
  - 保活心跳（keepalive）
  - 重连逻辑
- **不调用 loop() = 收不到消息**

**为什么需要心跳？**
- MQTT Broker 会检测客户端是否存活
- 长时间没有消息，Broker 认为客户端掉线
- 心跳告诉 Broker："我还活着"

---

### 2.3 连接 MQTT Broker

```cpp
bool NetworkManager::connectMQTT() {
    // 连接并配置 LWT（Last Will and Testament）
    if (mqttClient.connect(deviceID.c_str(),
                          MQTT_USER, MQTT_PASS,
                          getAvailabilityTopic().c_str(),  // LWT 主题
                          MQTT_QOS_STATE,
                          true,                            // retain
                          "offline")) {                    // LWT 内容

        // 订阅命令主题
        mqttClient.subscribe(getCommandTopic().c_str(), MQTT_QOS_COMMAND);

        // 发布 Discovery 配置
        publishDiscovery();

        // 发布初始状态
        publishAvailability(true);

        return true;
    }
    return false;
}
```

**LWT（Last Will and Testament）是什么？**
- MQTT 的"遗言"机制
- **作用：** 设备异常断线时，Broker 自动发布 LWT
- **示例：**
  - 正常断线：设备主动发送 "offline"
  - 异常断线（断电、崩溃）：Broker 自动发布 "offline"
- HA 通过这个知道设备是否在线

**订阅主题是什么？**
- 告诉 Broker："我对这个主题的消息感兴趣"
- 以后有消息发到这个主题，Broker 会推给我
- **示例：** 订阅 `smart-drying/AABBCCDDEEFF/command`
- 用户发送命令时，Broker 会推给你的 ESP32

---

## 三、Home Assistant Discovery（自动发现）

### 3.1 发布 Discovery 配置

```cpp
bool NetworkManager::publishDiscovery() {
    char buffer[1024];
    buildDiscoveryJSON(buffer, sizeof(buffer));
    mqttClient.publish(getDiscoveryTopic().c_str(), buffer, true);
}
```

**Discovery JSON 内容：**
```json
{
  "device": {
    "identifiers": "AABBCCDDEEFF",
    "name": "Smart Drying Module",
    "model": "ESP32-C3",
    "manufacturer": "Custom"
  },
  "name": "Smart Drying Module",
  "unique_id": "smart-drying-climate-AABBCCDDEEFF",
  "min_humidity": 30,
  "max_humidity": 70,
  "humidity_step": 5,
  "modes": ["auto", "manual", "off"],
  "power_command_topic": "smart-drying/AABBCCDDEEFF/command",
  "target_humidity_command_topic": "smart-drying/AABBCCDDEEFF/command",
  "temperature_state_topic": "smart-drying/AABBCCDDEEFF/state",
  "current_humidity_topic": "smart-drying/AABBCCDDEEFF/state",
  "availability_topic": "smart-drying/AABBCCDDEEFF/availability",
  "payload_on": "ON",
  "payload_off": "OFF"
}
```

**Discovery 是什么？**
- HA 的自动发现机制
- 传统方式：手动添加设备（填写 MQTT 主题、类型等）
- Discovery 方式：设备自己告诉 HA："我是 XXX，有这些功能"

**Discovery 主题：**
```
homeassistant/climate/smart-drying-AABBCCDDEEFF/config
```
- HA 自动监听 `homeassistant/xxx/config` 主题
- 收到 Discovery 配置，自动创建实体

**为什么 `retained=true`？**
- 保留消息，HA 重启后还能重新发现设备

---

### 3.2 发布状态（每 5 秒）

```cpp
void taskNetwork() {
    if (now - lastStatePublish >= 5000) {
        SystemState state = ControlSystem::getState();
        NetworkManager::publishState(state);
        lastStatePublish = now;
    }
}
```

**State JSON 内容：**
```json
{
  "power": "ON",
  "mode": "auto",
  "current_temperature": 45.2,
  "current_humidity": 52.3,
  "target_humidity": 50.0,
  "ptc_pwm": 75,
  "fan_pwm": 80
}
```

**为什么每 5 秒发布一次？**
- HA 需要实时更新 UI
- 太快浪费带宽，太慢 UI 滞后
- 5 秒是平衡点

---

### 3.3 发布 Availability（每 60 秒）

```cpp
bool NetworkManager::publishAvailability(bool available) {
    const char* payload = available ? "online" : "offline";
    return mqttClient.publish(getAvailabilityTopic().c_str(), payload, true);
}
```

**HA 如何知道设备是否在线？**
- 监听 `smart-drying/AABBCCDDEEFF/availability` 主题
- 收到 "online" → 设备在线
- 收到 "offline" → 设备离线（正常或异常断线）
- 长时间没有心跳 → HA 判定离线

---

## 四、消息接收和处理

### 4.1 收到 MQTT 消息

```cpp
void NetworkManager::mqttCallback(char* topic, byte* payload, unsigned int length) {
    // 复制并转成字符串
    char message[length + 1];
    memcpy(message, payload, length);
    message[length] = '\0';

    // 处理命令
    processCommand(message);

    // 如果设置了回调，也调用
    if (commandCallback != nullptr) {
        commandCallback(message);
    }
}
```

**回调触发时机：**
- HA 用户点击按钮
- HA 自动化触发
- 其他 MQTT 客户端发送命令

---

### 4.2 解析 JSON 命令

```cpp
void NetworkManager::processCommand(const char* payload) {
    // 解析 JSON
    StaticJsonDocument<128> doc;
    deserializeJson(doc, payload);

    // 处理电源命令
    if (doc.containsKey("power")) {
        const char* power = doc["power"];
        if (strcmp(power, "ON") == 0) {
            ControlSystem::enablePTC(true);
            ControlSystem::startSoftStart();
        } else if (strcmp(power, "OFF") == 0) {
            ControlSystem::enablePTC(false);
        }
    }

    // 处理湿度目标
    if (doc.containsKey("target_humidity")) {
        float target = doc["target_humidity"];
        ControlSystem::setTargetHumidity(target);
    }

    // 处理模式切换
    if (doc.containsKey("mode")) {
        const char* mode = doc["mode"];
        if (strcmp(mode, "auto") == 0) ControlSystem::setMode(MODE_AUTO);
        // ...
    }
}
```

**示例命令：**
```json
{"power": "ON"}
{"target_humidity": 55.0}
{"mode": "manual"}
```

---

## 五、完整 MQTT 通信流程图

```
┌─────────────────┐
│   Home Assistant│
└────────┬────────┘
         │ 1. Discovery
         │    homeassistant/.../config
         ↓
┌─────────────────┐      2. LWT       ┌─────────────┐
│   MQTT Broker   │◄──────────────────│   ESP32-C3  │
│  (Mosquitto)    │                    │NetworkMgr   │
└────────┬────────┘                    └─────────────┘
         │                                    │
         │ 3. Subscribe                       │ 4. State
         │    .../command                    │    .../state
         │                                    │
         │                                    │ 5. Heartbeat
         │                                    │    .../availability
         │                                    │
         │                                    │
         │ 6. Command (HA → Broker → ESP32)  │
         │    {"power": "ON"}                │
         │                                    │
         │                                    │ 7. Execute
         │                                    │    enablePTC(true)
```

---

## 六、Home Assistant UI 展示

Discovery 发布后，HA 自动创建 **Climate 实体**（温控器）：

```
┌─────────────────────────────┐
│  Smart Drying Module        │
├─────────────────────────────┤
│  Power:    [ON]  [OFF]      │
│  Mode:     [Auto] [Manual]  │
│                             │
│  Humidity:     52.3 %       │
│  Target:       50.0 %       │
│  [35]  [40]  [45]  [50]     │
│                             │
│  Temperature:  45.2 °C      │
│  PTC PWM:      75 %         │
│  Fan PWM:      80 %         │
└─────────────────────────────┘
```

用户点击按钮，HA 发送 MQTT 命令 → Broker 转发 → ESP32 执行 → 状态更新 → HA 收到 → UI 刷新

---

## 七、MQTT 概念总结

| 概念 | 说明 | 类比 |
|------|------|------|
| **Broker** | 消息中转服务器 | 邮局 |
| **Topic** | 消息主题 | 收件人地址 |
| **Payload** | 消息内容 | 信件内容 |
| **Publish** | 发布消息 | 寄信 |
| **Subscribe** | 订阅主题 | 订阅报纸 |
| **QoS** | 服务质量等级 | 快递/平邮/挂号信 |
| **LWT** | 遗言 | 死亡证明 |
| **Retain** | 保留消息 | 邮局存档 |

---

## 八、NetworkManager 代码分析

### 8.1 代码结构（483 行）

| 功能 | 代码行数 | 复杂度 | 可简化 |
|------|----------|--------|--------|
| WiFi 管理 | ~50 | 低 | ❌ |
| MQTT 管理 | ~80 | 低 | ❌ |
| JSON 构建 | ~150 | 中 | ✅ ~50 行 |
| 命令处理 | ~60 | 中 | ❌ |
| Topic 拼接 | ~20 | 低 | ✅ ~10 行 |
| Device ID | ~30 | 低 | ✅ ~5 行 |
| **总计** | **483** | - | **~65 行** |

### 8.2 核心方法

#### 初始化方法
- `init()` - 总初始化入口
- `initWiFi()` - 启动 WiFi
- `initMQTT()` - 配置 MQTT

#### 运行时方法
- `update()` - 每周期调用（WiFi + MQTT）
- `updateWiFi()` - WiFi 状态检查和重连
- `updateMQTT()` - MQTT 状态检查、loop、心跳

#### 发布方法
- `publishState()` - 发布系统状态（每 5s）
- `publishAttributes()` - 发布设备属性
- `publishAvailability()` - 发布在线状态（每 60s）
- `publishDiscovery()` - 发布 HA Discovery 配置

#### 接收方法
- `mqttCallback()` - MQTT 消息回调
- `processCommand()` - 解析并执行 JSON 命令

#### 辅助方法
- `buildStateJSON()` - 构建状态 JSON
- `buildAttributesJSON()` - 构建属性 JSON
- `buildDiscoveryJSON()` - 构建 Discovery JSON
- `getStateTopic()` / `getCommandTopic()` 等 - Topic 拼接

---

## 九、关键设计模式

### 9.1 单例模式
所有方法都是 `static`，不需要实例化：

```cpp
class NetworkManager {
public:
    static void init();
    static void update();
    static bool isConnected();
    // ...
};
```

**优点：**
- 简单易用，全局访问
- 无需传递对象指针

### 9.2 异步更新
用 FreeRTOS 任务定期调用 `update()`：

```cpp
void taskNetwork(void* pvParameters) {
    for (;;) {
        NetworkManager::update();
        vTaskDelay(500);  // 500ms 周期
    }
}
```

**优点：**
- 不阻塞主线程
- 独立控制网络逻辑

### 9.3 错误容忍
断线自动重连，不影响主功能：

```cpp
void updateWiFi() {
    if (WiFi.status() == WL_CONNECTED) return;
    if (now - lastAttempt >= 10000) {
        WiFi.reconnect();
    }
}
```

**优点：**
- 网络波动不会导致系统崩溃
- 自动恢复

### 9.4 HA Discovery
免配置，即插即用：

```cpp
publishDiscovery();  // 自动通知 HA
```

**优点：**
- 用户无需手动配置
- 支持多设备自动识别

---

## 十、常见问题

### Q1: 为什么需要 `mqttClient.loop()`？
A: PubSubClient 库要求每周期调用一次，用于：
- 处理接收的消息
- 保活心跳（keepalive）
- 重连逻辑

**不调用 loop() 的后果：** 收不到消息，最终被 Broker 断开。

---

### Q2: LWT 和正常断线有什么区别？
A:
- **正常断线：** 设备主动发送 "offline"
- **异常断线：** Broker 自动发送 LWT "offline"

HA 两种情况都能正确处理。

---

### Q3: Discovery 为什么需要 `retained=true`？
A: 保留消息在 Broker，HA 重启后能重新发现设备。否则 HA 重启后设备会消失。

---

### Q4: 为什么 Heartbeat 是 60 秒，State 是 5 秒？
A:
- **Heartbeat：** 只是告知在线状态，频率不需要太高
- **State：** 需要实时更新 UI，频率稍高

平衡：减少带宽消耗，同时保证用户体验。

---

### Q5: Device ID 为什么不用随机数？
A:
- 随机数每次重启会变化
- HA Discovery 会识别为新设备
- 使用 MAC 地址保证唯一且稳定

---

## 十一、总结

**NetworkManager 核心职责：**
1. WiFi 连接和重连
2. MQTT 连接和消息处理
3. HA Discovery 自动注册
4. 系统状态发布
5. 命令接收和执行

**MQTT + HA 集成优势：**
- 自动发现，零配置
- 实时双向通信
- 支持自动化
- 状态可视化

**代码质量：**
- 单例模式，简洁易用
- 异步更新，不阻塞
- 错误容忍，自动恢复
- 模块化设计，易于维护

---

## 参考资源

- [MQTT 3.1.1 规范](http://docs.oasis-open.org/mqtt/mqtt/v3.1.1/os/mqtt-v3.1.1-os.html)
- [Home Assistant MQTT Discovery](https://www.home-assistant.io/docs/mqtt/discovery/)
- [PubSubClient 文档](https://pubsubclient.knolleary.net/)
