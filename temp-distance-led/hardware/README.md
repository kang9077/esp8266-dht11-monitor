# 硬件图纸：接线图 + PCB 打版图

本目录是 `ESP8266_TempDistance_LED` 的两张硬件图纸与可直接下单的制板文件，对应固件 **v2.1**。

| 文件 | 用途 |
|---|---|
| `wiring_diagram.svg` | **接线图**：面包板/洞洞板按图接线，含引脚对应、分压电路、灯效支路 |
| `pcb/pcb_layout.svg` | **PCB 打版图**：载板顶视图（顶层走线红 / 底层走线蓝 / 焊盘金色 / 丝印白色） |
| `pcb/ESP8266-Carrier-V1_gerber.zip` | **下单用压缩包**：直接上传嘉立创等打样厂 |
| `pcb/gerber/` | 压缩包内 8 个源文件（GTL/GBL/GTS/GBS/GTO/GKO + PTH/NPTH 钻孔） |

SVG 用浏览器（Edge / Chrome）直接打开即可，可无限放大不糊。

---

## 一、接线图（wiring_diagram.svg）

核心 10 根线，与固件引脚定义一一对应：

| ESP8266 引脚 | 接到 | 说明 |
|---|---|---|
| D4（GPIO2） | DHT11 DATA | DHT11 VCC → **3V3**，GND → GND（不要接 5V） |
| D1（GPIO5） | R3 330Ω → LED 正极（长脚），LED 负极 → GND | 状态指示 LED |
| D6（GPIO12） | WS2812 DIN | WS2812 5V → 开发板 VIN（USB 5V），GND → GND |
| D5（GPIO14） | HC-SR04 TRIG | |
| D2（GPIO4） | 分压节点 | 节点经 **R1 1kΩ** 接 Echo，经 **R2 2kΩ** 接 GND |
| 3V3 / GND | DHT11 VCC / GND | |
| VIN | 5V 母线（WS2812、HC-SR04 VCC、C1） | 开发板 USB 5V 输出 |
| GND | 所有模块 GND 共地 | |

要点：

1. **HC-SR04 Echo 是 5V 输出**：必须 `Echo → 1kΩ → 节点 → D2`，且 `节点 → 2kΩ → GND`，节点电压约 3.3V 才能进 ESP8266。
2. **WS2812 电源**：8 颗灯珠并在 5V 与 GND 之间加 **C1 470µF** 电解电容（长脚接 5V），减少上电冲击与闪烁。
3. **状态 LED 极性**：长脚（正极）朝 D1 一侧、短脚经 330Ω 回 GND；若接反不亮，把固件里 `STATUS_LED_ON` 改成 `LOW`。
4. 图里所有接地符号彼此相通，最终回到开发板 GND。

---

## 二、PCB 打版图（pcb/pcb_layout.svg）

一块 **100 × 70 mm、2 层、1.6 mm、1 oz 铜厚、全通孔（THT）** 的 NodeMCU 载板，把所有器件集中在板子上：

- 左上 **U1**：两排 15P 母座，直接插 NodeMCU v2（窄版，排距 0.9 in = 22.86 mm）
- 板上已布好分压电阻 **R1 1kΩ / R2 2kΩ**、LED 限流 **R3 330Ω**、状态灯 **LED1**、**C1 470µF**
- 接口排针：**J1 DHT11**（DATA/3V3/GND）、**J2 HC-SR04**（TRIG/ECHO/GND/5V）、**J3 WS2812**（DIN/5V/GND）
- 四角 4 个 **Ø3.2 mm 安装孔**（M3 螺丝）
- 线宽：信号 0.50 mm、5V 0.80 mm；过孔/焊盘 Ø1.5~1.7 mm / 钻孔 Ø0.8~1.0 mm；最小间距 ≥ 0.23 mm，普通打样厂工艺即可做

### 下单方法（嘉立创为例）

1. 打开嘉立创下单页 → **上传 Gerber** → 选 `pcb/ESP8266-Carrier-V1_gerber.zip`。
2. 自动识别为 2 层板；核对：**尺寸 100×70 mm、板厚 1.6 mm、1 oz、绿油白字、喷锡（HASL）、无贴片**。
3. 数量选 5 片（打样通常几十元），直接下单即可。
4. 若用其它厂（PCBWay、捷配等），同样上传该 zip 即可，不需要改任何参数。

### 元件清单（BOM）

| 位号 | 规格 | 数量 | 备注 |
|---|---|---|---|
| U1 | 2.54 mm 单排母座 15P | 2 | 插 NodeMCU v2；或直接用 2×15P 排针焊死 |
| R1 | 1kΩ 直插电阻（1/4W） | 1 | Echo 分压上臂 |
| R2 | 2kΩ 直插电阻（1/4W） | 1 | Echo 分压下臂 |
| R3 | 330Ω 直插电阻（1/4W） | 1 | 状态 LED 限流 |
| LED1 | 3mm 或 5mm 直插 LED（任意色） | 1 | 长脚为正极，丝印方框一侧 |
| C1 | 470µF / 10V 电解电容 | 1 | ⌀8×12mm 左右可放入；丝印 `+` 为长脚 |
| J1 | 2.54 mm 排针 3P | 1 | 接 DHT11 模块 |
| J2 | 2.54 mm 排针 4P | 1 | 接 HC-SR04 |
| J3 | 2.54 mm 排针 3P | 1 | 接 WS2812 |
| — | M3 螺丝 + 铜柱 | 4 套 | 固定载板 |

### 焊接与首次上电检查

1. 焊接顺序：先电阻 R1/R2/R3 → 再 LED1 → 排针 J1/J2/J3 → 最后 C1 与 U1 母座（先插好 NodeMCU **不要通电**，再焊母座可保证垂直）。
2. 焊完先别插模块：万用表测 **VIN 与 GND 之间不短路**、3V3 与 GND 不短路。
3. 插上 NodeMCU 与各模块、USB 上电，串口 115200 应看到 `Temp: .. C | Hum: .. % | Dist: ...` 日志。
4. 先接 DHT11 与状态灯，再逐个插 HC-SR04、WS2812，方便定位问题。

> ⚠️ **板型注意**：本 PCB 的 U1 排母按 **NodeMCU v2（窄版，排距 22.86 mm / 0.9 in，CP2102）** 设计。若手上是 **NodeMCU v3（LoLin 宽版，排距 25.4 mm / 1.0 in，CH340）**，两排母座直接插不上，需要改排母位置重新打样，或先用杜邦线按接线图连接（功能完全一样）。

---

## 三、重新生成 / 校验

图纸和制板文件由脚本生成，改参数后可一键重出：

```bash
python tools/gen_pcb.py        # 重新生成 pcb_layout.svg + gerber/ + zip
python tools/check_pcb.py      # 几何校验（线间距、短路、网络连通性），应输出 ERRORS: 0
python tools/gen_wiring.py     # 重新生成 wiring_diagram.svg
```

> PCB 布局图丝印仅用于核对位置，实际以 `gerber/` 内文件为准；丝印压到焊盘的部分制板时会被自动裁掉，不影响焊接。
