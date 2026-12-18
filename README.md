# ESP8266 + DHT11 温湿度监控

零基础学习项目：ESP8266 开发板读取 DHT11 温湿度，串口输出 + 网页实时显示。

## 接线
- DHT11 VCC -> 3.3V
- DHT11 GND -> GND
- DHT11 DATA -> D4 (GPIO2)
- 状态 LED -> D1 (GPIO5) 与 GND 之间
- 裸 DHT11 需在 VCC 与 DATA 间接 4.7k 上拉电阻

## 功能
- 串口 115200 每 2 秒打印温湿度
- 浏览器访问设备 IP 查看实时温湿度（每 2 秒刷新）
- 网页 /config 配置 WiFi，连不上自动开热点
- LED 状态：WiFi 未连慢闪、读数失败快闪、正常每 2 秒闪一下

## 烧录
Arduino IDE，板型 NodeMCU 1.0 (ESP-12E)，Upload Speed 57600。

## 备注
首次 GitHub 实操练习：完成 clone → add → commit → push 全流程。

## 衍生版本：温湿度 + 超声波互动灯效 + 监测页

`temp-distance-led/` 目录是在本项目基础上扩展的完整版：8 颗 WS2812 灯珠（高温红灯 / 低温绿灯 / 超声波随机彩灯）、HC-SR04 测距互动，以及每 2 秒自动刷新的 Web 监测页（支持热点和局域网访问）。详见 [temp-distance-led/README.md](temp-distance-led/README.md)。
