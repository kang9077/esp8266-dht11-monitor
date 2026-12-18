/*
 * ============================================================
 *  ESP8266 温湿度 + 超声波互动灯效 + Web 监测页（v2）
 * ============================================================
 *
 *  接线（与面包板一致）：
 *    D4  (GPIO2)  -> DHT11  DATA
 *    D1  (GPIO5)  -> 状态指示 LED 正极（负极接 GND，高电平点亮）
 *    D6  (GPIO12) -> WS2812 DIN（8 颗灯珠）
 *    D2  (GPIO4)  -> HC-SR04 Echo
 *    D5  (GPIO14) -> HC-SR04 Trig
 *
 *  灯效规则（v2）：
 *    1) 绿灯低温：温度 <= 24°C 开始，24°C 亮 1 颗、23°C 亮 2 颗、22°C 亮 3 颗 ……
 *       每跌 1°C 多亮 1 颗，最多 8 颗（17°C 及以下满 8 颗）。绿灯亮度调暗（45/255）。
 *    2) 红灯高温：温度 >= 26°C 开始，26°C 亮 1 颗、26.5°C 亮 2 颗、27°C 亮 3 颗、
 *       27.5°C 亮 4 颗 …… 每升 0.5°C 多亮 1 颗，最多 8 颗（29.5°C 及以上满 8 颗）。
 *    3) 24°C < 温度 < 26°C：灯珠全灭。
 *    4) 超声波互动（最高优先级，完全接管灯珠）：
 *       手/物体在 <= 50cm 时开始亮随机彩灯，50cm 约 1 颗，越近亮得越多，
 *       <= 10cm 时 8 颗全亮；颜色（每颗独立随机色相）每 180ms 变化一次；
 *       移开后需持续 900ms 无有效近距离回波才退出（防软物体回波抖动导致
 *       彩灯与温度灯交替闪烁），退出后恢复温度显示。
 *    5) 状态指示 LED（D1）：
 *       正常待机 -> 每 2 秒短闪一下（心跳）
 *       温度报警 / 感应到物体 -> 常亮
 *       DHT11 连续 15 秒无有效数据 -> 快闪
 *
 *  Web 监测页：
 *    - 设备固定开热点：SSID  ESP8266-Weather   密码  12345678
 *      手机/电脑连热点后访问  http://192.168.4.1
 *    - 在页面最下方 "WiFi 设置" 填入家里路由器（2.4G）的名称和密码并保存，
 *      设备重启后会同时连上路由器（AP 热点保持开启）：
 *        同一局域网访问  http://<设备IP>  或  http://esp8266-weather.local
 *    - 页面显示：当前温度、湿度、超声波距离、灯效状态，以及最近 5 分钟的
 *      温度 / 湿度变化曲线（每 5 秒采样一点，环形缓冲 64 点）。
 *
 *  串口（115200）：每秒打印一行运行日志，另外支持以下命令（回车结束）：
 *    wifi <SSID> <密码>  保存 WiFi 并重启（方便批量/远程配置）
 *    status              打印当前状态
 *    resetwifi           清除已保存的 WiFi（恢复纯热点模式）
 *
 *  可调参数都在下面 "可调参数" 区域。
 * ============================================================
 */

#include <Arduino.h>
#include <DHTesp.h>
#include <Adafruit_NeoPixel.h>
#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>
#include <ESP8266mDNS.h>
#include <EEPROM.h>
#include "web_page.h"

/* ======================= 引脚定义 ======================= */
#define PIN_DHT      D4   // GPIO2  DHT11 DATA
#define PIN_STATUS   D1   // GPIO5  状态指示 LED（高电平点亮）
#define PIN_WS       D6   // GPIO12 WS2812 DIN
#define PIN_ECHO     D2   // GPIO4  HC-SR04 Echo
#define PIN_TRIG     D5   // GPIO14 HC-SR04 Trig

/* ======================= 灯效可调参数 ======================= */
#define LED_COUNT               8      // 灯珠数量

#define TEMP_RED_BRIGHTNESS     90     // 红灯亮度 0~255
#define TEMP_GREEN_BRIGHTNESS   45     // 绿灯亮度 0~255（调暗一些，不刺眼）
#define RAND_BRIGHTNESS_MIN     90     // 随机彩灯最低亮度
#define RAND_BRIGHTNESS_MAX     150    // 随机彩灯最高亮度
#define RAND_COLOR_INTERVAL_MS  180    // 随机颜色刷新周期(ms)

#define TEMP_COLD_START_C       24.0f  // <=24°C 亮绿灯：24->1颗，23->2颗，22->3颗 …
#define TEMP_HOT_START_C        26.0f  // >=26°C 亮红灯：26->1颗，26.5->2颗，27->3颗 …
#define TEMP_HOT_STEP_C         0.5f   // 红灯每升 0.5°C 多亮 1 颗

#define DIST_TRIGGER_CM         50.0f  // <=50cm 开始亮彩灯（50cm -> 1 颗）
#define DIST_NEAR_CM            10.0f  // <=10cm 亮满 8 颗
#define DIST_HYST_CM            3.0f   // 熄灭迟滞：超过 53cm 才退出感应状态
#define DIST_HOLD_MS            900    // 感应状态下丢回波/超距需持续这么久才交还温度灯（防闪烁）

/* ======================= 时序参数 ======================= */
#define DHT_INTERVAL_MS         2000   // DHT11 正常读取周期（DHT11 需 >=1s）
#define DHT_RETRY_MS            1300   // DHT11 读取失败后的重试间隔
#define DHT_TIMEOUT_MS          15000  // 连续 15 秒无有效读数才判定传感器异常
#define SONAR_INTERVAL_MS       60     // 超声波测距周期
#define SONAR_LOST_LIMIT        3      // 连续 3 次无回波判定目标消失

#define STATUS_HEARTBEAT_MS     2000   // 心跳周期
#define STATUS_HEARTBEAT_ON_MS  80     // 心跳点亮时长
#define STATUS_FAST_MS          100    // 异常快闪半周期
#define STATUS_LED_ON           HIGH   // 若 LED 接法相反（低电平亮）改成 LOW

/* ======================= 历史数据 ======================= */
#define HIST_LEN                64     // 环形缓冲点数
#define HIST_INTERVAL_MS        5000   // 5 秒一个采样点
#define HIST_WINDOW_S           300    // 页面展示最近 5 分钟

/* ======================= WiFi / 配网 ======================= */
static const char AP_SSID[]     = "ESP8266-Weather";
static const char AP_PASS[]     = "12345678";
static const char STA_HOSTNAME[] = "esp8266-weather";
#define EEPROM_SIZE             128
#define CFG_MAGIC               0x57494649UL   // "WIFI"

struct WifiStore {
  uint32_t magic;
  char     ssid[33];
  char     pass[65];
};

/* ======================= 全局对象 ======================= */
DHTesp dht;
Adafruit_NeoPixel strip(LED_COUNT, PIN_WS, NEO_GRB + NEO_KHZ800);
ESP8266WebServer server(80);

/* ======================= 运行状态 ======================= */
float tempC = NAN;            // 最近一次有效温度
float humPct = NAN;           // 最近一次有效湿度
bool  dhtValid = false;       // DHT 数据是否可用
uint32_t lastDhtOkMs = 0;     // 最近一次成功读取的时间
bool  dhtRetryPending = false;

float distCm = -1.0f;         // 平滑后的距离，-1 表示无目标/无回波
uint8_t sonarLostCount = 0;
bool  handActive = false;     // 感应状态（带迟滞 + 保持）
float lastHandDistCm = -1.0f; // 感应期间最后一次有效距离（丢回波时沿用）
uint32_t lastNearMs = 0;      // 最近一次确认在感应范围内的时刻

enum DisplayMode : uint8_t { DISP_OFF = 0, DISP_TEMP_RED, DISP_TEMP_GREEN, DISP_RANDOM };
DisplayMode curMode = DISP_OFF;   // 当前已输出到灯珠的模式
uint8_t     curCount = 0;         // 当前已输出到灯珠的颗数
uint32_t    lastRandTick = 0;     // 上次随机换色时间

uint32_t lastDhtRead = 0;
uint32_t lastSonarPing = 0;
uint32_t lastPrint = 0;

struct HistSample {
  uint32_t s;   // 采样时刻（开机秒数）
  float    t;   // 温度
  float    h;   // 湿度
};
HistSample hist[HIST_LEN];
uint8_t  histHead = 0;        // 下一个写入位置
uint8_t  histCount = 0;       // 有效点数
uint32_t lastHistMs = 0;

uint32_t restartAtMs = 0;     // 非 0 表示到点重启

/* ======================= 阈值映射 ======================= */

// 高温：26°C -> 1 颗，26.5°C -> 2 颗，27°C -> 3 颗 …… 封顶 8 颗
static uint8_t hotCount(float t) {
  if (isnan(t) || t < TEMP_HOT_START_C) return 0;
  int n = (int)floorf((t - TEMP_HOT_START_C) / TEMP_HOT_STEP_C) + 1;
  if (n < 1) n = 1;
  if (n > LED_COUNT) n = LED_COUNT;
  return (uint8_t)n;
}

// 低温：24°C -> 1 颗，23°C -> 2 颗，22°C -> 3 颗 …… 封顶 8 颗
static uint8_t coldCount(float t) {
  if (isnan(t) || t > TEMP_COLD_START_C) return 0;
  int n = (int)floorf(TEMP_COLD_START_C - t) + 1;
  if (n < 1) n = 1;
  if (n > LED_COUNT) n = LED_COUNT;
  return (uint8_t)n;
}

// 距离 -> 颗数：50cm -> 1 颗，10cm 及以内 -> 8 颗，中间线性插值
static uint8_t distToCount(float d) {
  if (d <= 0.0f || d > DIST_TRIGGER_CM) return 0;
  if (d <= DIST_NEAR_CM) return LED_COUNT;
  float ratio = (DIST_TRIGGER_CM - d) / (DIST_TRIGGER_CM - DIST_NEAR_CM);  // 0 ~ 1
  int n = (int)(ratio * (LED_COUNT - 1) + 0.5f) + 1;
  if (n < 1) n = 1;
  if (n > LED_COUNT) n = LED_COUNT;
  return (uint8_t)n;
}

/* ======================= 传感器读取 ======================= */

// 读取 DHT11：成功返回 true。
// DHT11 偶发时序校验失败很常见，单次失败只当“这次没读到”，沿用上一次有效读数：
//   - 只要 15 秒内有过一次成功读数，灯效和网页都不断流；
//   - 连续 15 秒一次都读不到，才判定传感器异常（状态 LED 快闪）；
//   - 失败后由 loop 以 DHT_RETRY_MS 间隔快速重试。
static bool updateDHT() {
  TempAndHumidity th = dht.getTempAndHumidity();
  bool ok = (dht.getStatus() == DHTesp::ERROR_NONE &&
             !isnan(th.temperature) && !isnan(th.humidity) &&
             th.temperature > -20.0f && th.temperature < 80.0f);
  if (ok) {
    tempC = th.temperature;
    humPct = th.humidity;
    lastDhtOkMs = millis();
    dhtValid = true;
  } else if (dhtValid && (uint32_t)(millis() - lastDhtOkMs) > DHT_TIMEOUT_MS) {
    dhtValid = false;
  }
  return ok;
}

// HC-SR04 单次测距（cm），无回波返回 -1
static float readDistanceCm() {
  digitalWrite(PIN_TRIG, LOW);
  delayMicroseconds(4);
  digitalWrite(PIN_TRIG, HIGH);
  delayMicroseconds(10);
  digitalWrite(PIN_TRIG, LOW);

  unsigned long us = pulseIn(PIN_ECHO, HIGH, 30000UL);  // 30ms 超时 ≈ 5m
  if (us == 0) return -1.0f;
  return us * 0.01715f;   // 343 m/s / 2
}

// 超声波测距 + 平滑（无回波时保持 3 次再清除，避免灯闪）
static void updateSonar() {
  float raw = readDistanceCm();
  if (raw > 1.0f && raw < 400.0f) {
    if (distCm < 0.0f) distCm = raw;
    else distCm = distCm * 0.6f + raw * 0.4f;
    sonarLostCount = 0;
  } else {
    if (sonarLostCount < 255) sonarLostCount++;
    if (sonarLostCount >= SONAR_LOST_LIMIT) distCm = -1.0f;
  }
}

// 感应判定（超声波最高优先级）：
//   - 50cm 内立即进入随机彩灯；
//   - 进入后，距离在 53cm 内都保持；丢回波（<0）或超过 53cm 时，
//     必须连续持续 DIST_HOLD_MS 才退出，避免软物体回波抖动导致
//     彩灯与温度红/绿灯交替闪烁。
static bool handDetected(uint32_t now) {
  bool near = (distCm > 0.0f && distCm <= DIST_TRIGGER_CM);
  bool withinHyst = (distCm > 0.0f && distCm <= DIST_TRIGGER_CM + DIST_HYST_CM);

  if (near) {
    handActive = true;
    lastNearMs = now;
    lastHandDistCm = distCm;
  } else if (handActive) {
    if (withinHyst) {                 // 50~53cm 迟滞区：继续保持，但颗数按 1 颗
      lastNearMs = now;
      lastHandDistCm = distCm;
    } else if ((uint32_t)(now - lastNearMs) >= DIST_HOLD_MS) {
      handActive = false;             // 确认离开，才交还温度灯
      lastHandDistCm = -1.0f;
    }
  }
  return handActive;
}

/* ======================= 灯珠显示 ======================= */
static void updateDisplay(uint32_t now) {
  bool handNear = handDetected(now);

  DisplayMode wantMode = DISP_OFF;
  uint8_t wantCount = 0;

  if (handNear) {                                   // 超声波优先，完全接管灯珠
    wantMode = DISP_RANDOM;
    // 丢回波时沿用最后一次有效距离，颗数不会忽多忽少
    float d = (distCm > 0.0f) ? distCm : lastHandDistCm;
    uint8_t c = distToCount(d);
    wantCount = (c < 1) ? 1 : c;
  } else if (dhtValid) {
    uint8_t h = hotCount(tempC);
    uint8_t c = coldCount(tempC);
    if (h > 0)      { wantMode = DISP_TEMP_RED;   wantCount = h; }
    else if (c > 0) { wantMode = DISP_TEMP_GREEN; wantCount = c; }
  }

  if (wantMode == DISP_RANDOM) {
    bool needRefresh = (curMode != wantMode) || (curCount != wantCount) ||
                       (now - lastRandTick >= RAND_COLOR_INTERVAL_MS);
    if (!needRefresh) return;

    strip.clear();
    for (uint8_t i = 0; i < wantCount; i++) {
      uint16_t hue = (uint16_t)random(65536);     // 每颗灯珠独立随机色相
      uint8_t  val = (uint8_t)random(RAND_BRIGHTNESS_MIN, RAND_BRIGHTNESS_MAX + 1);
      strip.setPixelColor(i, strip.ColorHSV(hue, 255, val));
    }
    strip.show();
    lastRandTick = now;
  } else {
    if (curMode == wantMode && curCount == wantCount) return;

    strip.clear();
    if (wantMode == DISP_TEMP_RED) {
      for (uint8_t i = 0; i < wantCount; i++)
        strip.setPixelColor(i, strip.Color(TEMP_RED_BRIGHTNESS, 0, 0));
    } else if (wantMode == DISP_TEMP_GREEN) {
      for (uint8_t i = 0; i < wantCount; i++)
        strip.setPixelColor(i, strip.Color(0, TEMP_GREEN_BRIGHTNESS, 0));
    }
    strip.show();
  }

  curMode = wantMode;
  curCount = wantCount;
}

// 状态指示 LED
static void updateStatusLed(uint32_t now) {
  bool alarm = (curMode == DISP_TEMP_RED || curMode == DISP_TEMP_GREEN);
  bool handNear = (curMode == DISP_RANDOM);
  bool on;

  if (!dhtValid) {
    on = ((now / STATUS_FAST_MS) % 2 == 0);       // 传感器异常：快闪
  } else if (alarm || handNear) {
    on = true;                                     // 报警 / 感应到物体：常亮
  } else {
    on = ((now % STATUS_HEARTBEAT_MS) < STATUS_HEARTBEAT_ON_MS);  // 正常：心跳
  }
  digitalWrite(PIN_STATUS, on ? STATUS_LED_ON : !STATUS_LED_ON);
}

static const char* modeName(DisplayMode m) {
  switch (m) {
    case DISP_TEMP_RED:   return "RED(TEMP HOT)";
    case DISP_TEMP_GREEN: return "GREEN(TEMP COLD)";
    case DISP_RANDOM:     return "RANDOM(DIST)";
    default:              return "OFF";
  }
}

/* ======================= 历史采样 ======================= */
static void updateHistory(uint32_t now) {
  if (!dhtValid) return;
  if (histCount > 0 && (uint32_t)(now - lastHistMs) < HIST_INTERVAL_MS) return;
  lastHistMs = now;
  hist[histHead].s = now / 1000UL;
  hist[histHead].t = tempC;
  hist[histHead].h = humPct;
  histHead = (histHead + 1) % HIST_LEN;
  if (histCount < HIST_LEN) histCount++;
}

/* ======================= WiFi / 存储 ======================= */
static void loadWifi(WifiStore& st) {
  EEPROM.get(0, st);
  if (st.magic != CFG_MAGIC) {
    st.magic = 0;
    st.ssid[0] = '\0';
    st.pass[0] = '\0';
  }
  st.ssid[sizeof(st.ssid) - 1] = '\0';
  st.pass[sizeof(st.pass) - 1] = '\0';
}

static void saveWifi(const char* ssid, const char* pass) {
  WifiStore st;
  memset(&st, 0, sizeof(st));
  st.magic = CFG_MAGIC;
  strncpy(st.ssid, ssid, sizeof(st.ssid) - 1);
  strncpy(st.pass, pass, sizeof(st.pass) - 1);
  EEPROM.put(0, st);
  EEPROM.commit();
}

static void startWifi() {
  WiFi.persistent(false);
  WiFi.setAutoReconnect(true);
  WiFi.mode(WIFI_AP_STA);

  // 固定热点网段 192.168.4.1/24
  WiFi.softAPConfig(IPAddress(192, 168, 4, 1), IPAddress(192, 168, 4, 1), IPAddress(255, 255, 255, 0));
  bool apOk = WiFi.softAP(AP_SSID, AP_PASS, 1, false, 4);
  Serial.printf("[WiFi] softAP %s | SSID %s | IP %s\n",
                apOk ? "OK" : "FAIL", AP_SSID, WiFi.softAPIP().toString().c_str());

  WifiStore st;
  loadWifi(st);
  if (st.magic == CFG_MAGIC && st.ssid[0] != '\0') {
    WiFi.hostname(STA_HOSTNAME);
    WiFi.begin(st.ssid, st.pass);
    Serial.printf("[WiFi] STA connecting to \"%s\" ...\n", st.ssid);
  } else {
    Serial.println(F("[WiFi] no saved router -> AP only"));
  }
}

static bool staWasConnected = false;
static uint32_t lastWifiCheck = 0;

static void pollWifi(uint32_t now) {
  if ((uint32_t)(now - lastWifiCheck) < 1000) return;
  lastWifiCheck = now;
  bool conn = (WiFi.status() == WL_CONNECTED);
  if (conn && !staWasConnected) {
    Serial.printf("[WiFi] STA connected: %s | IP %s | RSSI %d\n",
                  WiFi.SSID().c_str(), WiFi.localIP().toString().c_str(), WiFi.RSSI());
    // mDNS 需要在 STA 连上之后再启动
    if (MDNS.begin(STA_HOSTNAME)) {
      MDNS.addService("http", "tcp", 80);
      Serial.printf("[mDNS] http://%s.local\n", STA_HOSTNAME);
    }
  } else if (!conn && staWasConnected) {
    Serial.println(F("[WiFi] STA disconnected"));
  }
  staWasConnected = conn;
}

/* ======================= Web 服务 ======================= */
static void handleRoot() {
  server.sendHeader("Cache-Control", "no-store, no-cache, must-revalidate, max-age=0");
  server.sendHeader("Pragma", "no-cache");
  server.send_P(200, PSTR("text/html; charset=utf-8"), PAGE_HTML, sizeof(PAGE_HTML) - 1);
}

static void handleApiData() {
  String j;
  j.reserve(400 + (int)histCount * 28);

  j += F("{\"temp\":");
  if (dhtValid) j += String(tempC, 1); else j += F("null");
  j += F(",\"hum\":");
  if (dhtValid) j += String(humPct, 1); else j += F("null");
  j += F(",\"valid\":"); j += dhtValid ? F("true") : F("false");
  j += F(",\"dist\":");  j += String(distCm, 1);
  j += F(",\"mode\":\""); j += modeName(curMode); j += '"';
  j += F(",\"count\":"); j += String(curCount);
  j += F(",\"uptime\":"); j += String(millis() / 1000UL);

  // 历史数据：按时间从旧到新，只给最近 5 分钟内的点
  j += F(",\"hist\":[");
  uint32_t nowS = millis() / 1000UL;
  uint8_t start = (histCount >= HIST_LEN) ? histHead : 0;
  bool first = true;
  for (uint8_t i = 0; i < histCount; i++) {
    uint8_t idx = (uint8_t)((start + i) % HIST_LEN);
    if ((uint32_t)(nowS - hist[idx].s) > HIST_WINDOW_S) continue;
    if (!first) j += ',';
    first = false;
    j += '[';
    j += String((unsigned long)hist[idx].s);
    j += ','; j += String(hist[idx].t, 1);
    j += ','; j += String(hist[idx].h, 1);
    j += ']';
  }
  j += F("],\"sta\":{\"connected\":");
  bool conn = (WiFi.status() == WL_CONNECTED);
  j += conn ? F("true") : F("false");
  j += F(",\"ssid\":\""); if (conn) j += WiFi.SSID(); j += '"';
  j += F(",\"ip\":\"");   if (conn) j += WiFi.localIP().toString(); j += '"';
  j += F(",\"rssi\":");   j += conn ? WiFi.RSSI() : 0;
  j += F("},\"ap\":{\"ssid\":\""); j += AP_SSID;
  j += F("\",\"ip\":\""); j += WiFi.softAPIP().toString();
  j += F("\"}}");

  server.sendHeader("Cache-Control", "no-store, no-cache, must-revalidate, max-age=0");
  server.sendHeader("Pragma", "no-cache");
  server.send(200, "application/json", j);
}

static void handleApiWifi() {
  String ssid = server.arg("ssid");
  String pass = server.arg("pass");
  ssid.trim();
  if (ssid.length() == 0 || ssid.length() > 32 || pass.length() > 64) {
    server.send(400, "application/json", "{\"ok\":false,\"msg\":\"ssid/pass 参数不合法\"}");
    return;
  }
  saveWifi(ssid.c_str(), pass.c_str());
  restartAtMs = millis() + 700;      // 等响应发出去再重启
  server.send(200, "application/json", "{\"ok\":true}");
}

static void handleNotFound() {
  server.send(404, "text/plain", "Not Found");
}

/* ======================= 串口命令（配网/调试） ======================= */
static void pollSerialCommand() {
  static char buf[112];
  static uint8_t len = 0;
  while (Serial.available() > 0) {
    char c = (char)Serial.read();
    if (c == '\r' || c == '\n') {
      if (len == 0) continue;
      buf[len] = '\0';
      if (strncmp(buf, "wifi ", 5) == 0) {
        char* p = buf + 5;
        while (*p == ' ') p++;
        char* sp = strchr(p, ' ');
        if (sp) {
          *sp = '\0';
          const char* ssid = p;
          const char* pass = sp + 1;
          if (strlen(ssid) > 0 && strlen(ssid) <= 32 && strlen(pass) <= 64) {
            saveWifi(ssid, pass);
            Serial.println(F("[WiFi] saved to EEPROM, restarting..."));
            delay(200);
            ESP.restart();
          }
        }
        Serial.println(F("[WiFi] usage: wifi <SSID> <password>"));
      } else if (strcmp(buf, "status") == 0) {
        Serial.printf("temp=%.1f hum=%.1f dist=%.1f mode=%s count=%d dht=%s sta=%d ip=%s ap=%s\n",
                      dhtValid ? tempC : NAN, dhtValid ? humPct : NAN, distCm,
                      modeName(curMode), curCount, dhtValid ? "OK" : dht.getStatusString(),
                      WiFi.status() == WL_CONNECTED ? 1 : 0,
                      WiFi.localIP().toString().c_str(), WiFi.softAPIP().toString().c_str());
      } else if (strcmp(buf, "resetwifi") == 0) {
        WifiStore st;
        memset(&st, 0, sizeof(st));
        EEPROM.put(0, st);
        EEPROM.commit();
        Serial.println(F("[WiFi] cleared, restarting..."));
        delay(200);
        ESP.restart();
      } else {
        Serial.println(F("[CMD] wifi <SSID> <pass> | status | resetwifi"));
      }
      len = 0;
    } else if (len < sizeof(buf) - 1) {
      buf[len++] = c;
    }
  }
}

/* =========================== setup =========================== */
void setup() {
  Serial.begin(115200);
  delay(200);

  // 状态 LED
  digitalWrite(PIN_STATUS, !STATUS_LED_ON);
  pinMode(PIN_STATUS, OUTPUT);
  digitalWrite(PIN_STATUS, !STATUS_LED_ON);

  // 超声波
  digitalWrite(PIN_TRIG, LOW);
  pinMode(PIN_TRIG, OUTPUT);
  digitalWrite(PIN_TRIG, LOW);
  pinMode(PIN_ECHO, INPUT);

  // DHT11
  dht.setup(PIN_DHT, DHTesp::DHT11);

  // WS2812
  strip.begin();
  strip.clear();
  strip.show();

  randomSeed(ESP.getCycleCount() ^ micros());

  // EEPROM + WiFi（热点 + 可选路由器）
  EEPROM.begin(EEPROM_SIZE);
  startWifi();

  // Web 服务 + mDNS
  server.on("/", HTTP_GET, handleRoot);
  server.on("/api/data", HTTP_GET, handleApiData);
  server.on("/api/wifi", HTTP_POST, handleApiWifi);
  server.onNotFound(handleNotFound);
  server.begin();

  Serial.println();
  Serial.println(F("=== ESP8266 Temp + Ultrasonic LED + Web (v2) ==="));
  Serial.printf("[Web] AP mode : http://%s  (SSID %s / pass %s)\n",
                WiFi.softAPIP().toString().c_str(), AP_SSID, AP_PASS);

  delay(1200);   // 等 DHT11 上电稳定
  dhtRetryPending = !updateDHT();

  lastDhtRead = millis();
  lastSonarPing = millis();
  lastPrint = millis();
}

/* =========================== loop =========================== */
void loop() {
  uint32_t now = millis();

  // 0) 串口命令 + WiFi 状态
  pollSerialCommand();
  pollWifi(now);

  // 1) 读取温湿度（失败时间隔 1.3s 重试，成功则回到 2s 周期）
  uint32_t dhtPeriod = dhtRetryPending ? DHT_RETRY_MS : DHT_INTERVAL_MS;
  if ((uint32_t)(now - lastDhtRead) >= dhtPeriod) {
    lastDhtRead = now;
    dhtRetryPending = !updateDHT();
  }

  // 2) 超声波测距
  if ((uint32_t)(now - lastSonarPing) >= SONAR_INTERVAL_MS) {
    lastSonarPing = now;
    updateSonar();
  }

  // 3) 灯珠显示
  updateDisplay(now);

  // 4) 状态 LED
  updateStatusLed(millis());

  // 5) 历史采样（5 秒一点）
  updateHistory(millis());

  // 6) Web 服务 + mDNS
  server.handleClient();
  MDNS.update();

  // 7) 延迟重启（配网保存后）
  if (restartAtMs != 0 && (int32_t)(millis() - restartAtMs) >= 0) {
    Serial.println(F("[SYS] restarting..."));
    delay(100);
    ESP.restart();
  }

  // 8) 串口日志（每秒一条）
  now = millis();
  if ((uint32_t)(now - lastPrint) >= 1000) {
    lastPrint = now;
    Serial.printf("Temp: %.1f C | Hum: %.0f %% | Dist: %.1f cm | Mode: %s x%d | DHT: %s\n",
                  dhtValid ? tempC : NAN, dhtValid ? humPct : NAN,
                  distCm, modeName(curMode), curCount,
                  dht.getStatusString());
  }

  yield();
}
