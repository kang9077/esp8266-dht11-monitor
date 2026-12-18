# ESP8266 温湿度 + 超声波互动灯效 + Web 监测页

基于 ESP8266（NodeMCU / ESP-12 兼容板）的小项目：DHT11 温湿度检测、HC-SR04 超声波感应、8 颗 WS2812 灯珠互动灯效，以及局域网/热点可访问的实时监测网页。

---

## 使用说明（照着做）

### 1. 准备材料

| 元件 | 数量 | 说明 |
|---|---|---|
| ESP8266 开发板（NodeMCU / ESP-12 兼容） | 1 | 带 USB 口，4MB Flash |
| DHT11 温湿度模块 | 1 | 3 脚：VCC / DATA / GND |
| HC-SR04 超声波模块 | 1 | 4 脚：VCC / Trig / Echo / GND |
| WS2812 灯珠（或灯条） | 8 颗 | 5V 供电，DIN 串接 |
| 普通 LED + 限流电阻 | 1 套 | 电阻 220Ω~1kΩ，状态指示用 |
| 电阻 1kΩ、2kΩ | 各 1 只 | 给 HC-SR04 的 Echo 分压 |
| 电容 100~1000µF | 1 只（建议） | 并在 WS2812 的 5V 与 GND 之间 |
| 面包板、杜邦线、USB 数据线 | 若干 | |

### 2. 接线（先拔掉 USB 再接线，全部接好后再上电）

| 功能 | 模块引脚 | 接到 ESP8266 | 备注 |
|---|---|---|---|
| 温湿度 | DHT11 DATA | **D4（GPIO2）** | DHT11 VCC → 3.3V，GND → GND |
| 状态指示 LED | 正极（长脚） | **D1（GPIO5）** | 负极串 220Ω~1kΩ 电阻接 GND |
| WS2812 灯带 | DIN | **D6（GPIO12）** | VCC → 5V（或开发板 VU/VIN），GND → GND |
| 超声波 | Echo | **D2（GPIO4）** | **不要直连**：Echo 先串 1kΩ 到 D2，再从 D2 接 2kΩ 到 GND（分压到约 3.3V） |
| 超声波 | Trig | **D5（GPIO14）** | |
| 超声波 | VCC / GND | 5V / GND | |

接线要点：

1. **DHT11**：VCC 接 3.3V（不要接 5V），DATA 接 D4。裸传感器需在 VCC 与 DATA 间加 4.7kΩ 上拉；三脚模块一般已自带。
2. **状态 LED**：长脚接 D1，短脚串电阻后接 GND。固件按“高电平点亮”写；若 LED 接法相反，把 `.ino` 里的 `STATUS_LED_ON` 从 `HIGH` 改成 `LOW`。
3. **WS2812**：DIN 接 D6，8 颗用 5V 供电；最好在灯珠电源两端并一颗 100~1000µF 电容。亮度已做限制，USB 供电一般够用。
4. **HC-SR04**：Echo 是 5V 输出，ESP8266 引脚只耐 3.3V，必须经 1kΩ + 2kΩ 分压后再接 D2。
5. 所有模块 GND 必须与开发板共地。

### 硬件图纸（接线图 / PCB 打版图）

- **接线图**：`hardware/wiring_diagram.svg`，浏览器直接打开，照着接线即可
- **PCB 打版图**：`hardware/pcb/pcb_layout.svg`（100×70mm 载板顶视图）
- **下单文件**：`hardware/pcb/ESP8266-Carrier-V1_gerber.zip`，直接上传嘉立创即可打样
- 下单步骤、元件清单（BOM）、焊接顺序和板型注意（v2 窄版 / v3 宽版）见 `hardware/README.md`

### 3. 环境准备与烧录

- 安装 Arduino IDE（或命令行 `arduino-cli`）。
- 开发板管理器添加地址：`https://arduino.esp8266.com/stable/package_esp8266com_index.json`，安装 **ESP8266 核心 3.1.2**。
- 库管理器安装 **Adafruit NeoPixel** 和 **DHT sensor library for ESPx**（提供 `DHTesp.h`）。
- 把 `ESP8266_TempDistance_LED.ino` 与 `web_page.h` 放在同一个文件夹（文件夹名与 `.ino` 同名）。
- 开发板选 **NodeMCU 1.0（ESP-12E Module）**，选对 COM 口，点上传；或命令行：

```bash
arduino-cli compile --fqbn esp8266:esp8266:nodemcuv2 --upload -p COM3 ESP8266_TempDistance_LED
```

> 端口按实际修改（Windows 常见为 COM3）。烧录失败先查 USB 驱动（CP210x / CH340）。

### 4. 首次上电与配网

1. 上电后在串口（115200）能看到每秒一行运行日志：`Temp: 23.5 C | Hum: 45 % | Dist: 268.0 cm | Mode: GREEN(TEMP COLD) x3 | DHT: OK`
2. 设备自带热点：**SSID `ESP8266-Weather`，密码 `12345678`**；连上后浏览器打开 **http://192.168.4.1** 即可看到监测页面。
3. 要连家里路由器（仅支持 2.4G WiFi）：
   - 网页方式：页面最下方“WiFi 设置”填名称和密码并保存，设备重启后自动连接；之后同一局域网用设备 IP 或 `http://esp8266-weather.local` 访问（热点保持开启）。
   - 串口方式：串口发 `wifi 你的WiFi名 你的密码` 回车。
4. 已保存的 WiFi 会记忆在 EEPROM，换网重新配置即可；串口发 `resetwifi` 可清除、恢复纯热点模式。

---

## 灯效规则

| 场景 | 条件 | 表现 |
|---|---|---|
| 高温红灯 | 温度 ≥ 26°C | 26°C 亮 1 颗，每升 0.5°C 多亮 1 颗（26.5→2、27→3…），最多 8 颗 |
| 低温绿灯 | 温度 ≤ 24°C | 24°C 亮 1 颗，每降 1°C 多亮 1 颗（23→2、22→3…），最多 8 颗；亮度调暗 |
| 常温 | 24°C < 温度 < 26°C | 灯珠全灭 |
| 超声波彩灯 | 距离 ≤ 50cm（最高优先级） | 随机彩色，50cm 约 1 颗，越近越多，≤10cm 亮满 8 颗；颜色每 180ms 刷新 |
| 退出感应 | 回波丢失或超过 53cm 持续 900ms | 交还温度灯，避免彩灯与红/绿灯交替闪烁 |

状态指示 LED（D1）：正常时每 2 秒心跳短闪；温度报警或感应到物体时保持常亮；DHT11 连续 15 秒无有效读数时快速闪烁。

## Web 监测页

- 设备固定开启热点：SSID `ESP8266-Weather`，密码 `12345678`，访问 `http://192.168.4.1`
- 页面底部“WiFi 设置”可填写家里路由器（仅 2.4G）名称和密码，保存后自动重启，同时保持热点开启
- 联网后同一局域网可访问设备 IP 或 `http://esp8266-weather.local`
- 页面每 2 秒自动刷新一次，显示当前温度、湿度、超声波距离、灯效状态，以及最近 5 分钟温湿度变化曲线
- 接口：`GET /api/data`（JSON），`POST /api/wifi`（`ssid`、`pass`）

## 串口命令（115200）

- `wifi <SSID> <密码>`：保存 WiFi 并重启
- `status`：打印当前状态
- `resetwifi`：清除已保存的 WiFi，恢复纯热点模式

## 常见问题

| 现象 | 排查 |
|---|---|
| 灯珠不亮或颜色不对 | 检查 DIN 是否接 D6、VCC 是否 5V、GND 是否共地；颜色顺序不对可改 `NEO_GRB` |
| 状态 LED 不亮 / 逻辑相反 | 确认 LED 极性；或把 `STATUS_LED_ON` 改成 `LOW` |
| 温度显示 `--` 或 DHT 报错 | DHT11 是否 3.3V 供电、DATA 是否接 D4、是否需要上拉；偶发单次失败属正常，连续 15 秒失败才报异常，期间沿用上次有效值 |
| 超声波数值乱跳 | 检查 Echo 是否经 1kΩ+2kΩ 分压、Trig 是否接 D5；避免软物/斜面/强反光 |
| 浏览器打不开页面 | 确认连着 `ESP8266-Weather` 热点，或与设备在同一路由器下；换网后重新配网 |
| DHT11 读数小幅跳变 | 传感器精度约 ±1~2°C，红灯 0.5°C 档位在相邻颗数间跳动属正常 |

## 文件说明

- `ESP8266_TempDistance_LED.ino`：主固件（传感器、灯效、WiFi、Web 服务）
- `web_page.h`：内嵌监测页面（不依赖外网资源，热点模式下也能完整显示）
- `preview_ui.html`：本地模拟数据预览页，仅用于查看界面和自动刷新效果，非真机数据
- `hardware/`：接线图 `wiring_diagram.svg`、PCB 打版图 `pcb/pcb_layout.svg`、制板压缩包 `pcb/ESP8266-Carrier-V1_gerber.zip`，说明见 `hardware/README.md`

## 可调参数

主要参数集中在 `ESP8266_TempDistance_LED.ino` 顶部：温度阈值、颗数步进、亮度、颜色刷新周期、超声波触发距离、迟滞与保持时间、历史采样周期等。
