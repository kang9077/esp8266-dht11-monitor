/*
 * ESP8266 + DHT11 温湿度监控
 * 接线：DHT11 VCC -> 3.3V, GND -> GND, DATA -> D4 (GPIO2)
 * 注意：若用的是裸 DHT11（非模块），DATA 与 VCC 之间需加 4.7kΩ 上拉电阻
 *
 * 行为：
 *  1. 串口每秒打印温湿度（波特率 115200）
 *  2. 浏览器访问设备 IP 可看实时温湿度（每 2 秒自动刷新）
 *  3. 网页 /config 可设置家里 WiFi；未配置或连不上时自动开热点 DHT11-Monitor
 */

#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>
#include <ESP8266mDNS.h>
#include <EEPROM.h>
#include <DHT.h>
#include <string.h>

#define DHTPIN D4          // NodeMCU / D1 mini 的 D4 = GPIO2
#define DHTTYPE DHT11
#define LED_PIN D1         // 状态指示灯：NodeMCU 的 D1 = GPIO5
#define LED_ACTIVE_HIGH 1  // 1=LED正极接D1/负极接GND；0=反接时改成这个
#define CFG_MAGIC "DHT1"

DHT dht(DHTPIN, DHTTYPE);
ESP8266WebServer server(80);

struct Config {
  char magic[5];
  char ssid[32];
  char pass[64];
} cfg;

bool wifiOk = false;
float lastTemp = NAN;
float lastHum = NAN;
unsigned long lastRead = 0;
bool ledFailed = false;
String netMode = "AP";
String devIP = "192.168.4.1";

static inline void ledWrite(bool on) {
  digitalWrite(LED_PIN, LED_ACTIVE_HIGH ? (on ? HIGH : LOW) : (on ? LOW : HIGH));
}

/* LED 状态：
 *  WiFi 未连上（含 AP 模式）：慢闪（1 秒亮灭）
 *  读数失败：快闪（0.3 秒亮灭）
 *  正常：每 2 秒随读数亮一下（心跳）
 */
void updateLed() {
  unsigned long now = millis();
  bool on;
  if (!wifiOk) {
    on = (now % 1000) < 500;
  } else if (ledFailed) {
    on = (now % 300) < 150;
  } else {
    on = (now - lastRead) < 200;
  }
  ledWrite(on);
}

/* ---------------- 配置存取 ---------------- */
void loadConfig() {
  EEPROM.begin(sizeof(cfg));
  EEPROM.get(0, cfg);
  if (strcmp(cfg.magic, "DHT1") != 0) {
    memset(&cfg, 0, sizeof(cfg));
  }
}

void saveConfig() {
  EEPROM.begin(sizeof(cfg));
  EEPROM.put(0, cfg);
  EEPROM.commit();
}

/* --------------- 传感器读取 ---------------- */
void readSensor() {
  float h = dht.readHumidity();
  float t = dht.readTemperature();
  if (!isnan(h) && !isnan(t)) {
    lastHum = h;
    lastTemp = t;
    ledFailed = false;
    Serial.printf("[DHT11] 温度: %.1f °C   湿度: %.1f %%\n", t, h);
  } else {
    ledFailed = true;
    Serial.println("[DHT11] 读取失败，请检查接线（VCC/GND/D4）或稍后再试");
  }
}

/* ---------------- 网页内容 ---------------- */
const char PAGE_MAIN[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang="zh-CN">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>DHT11 温湿度监控</title>
<style>
*{box-sizing:border-box}body{margin:0;min-height:100vh;display:flex;align-items:center;justify-content:center;background:#0f172a;color:#e2e8f0;font-family:-apple-system,"Microsoft YaHei",sans-serif}
.card{width:min(420px,92vw);background:#1e293b;border:1px solid #334155;border-radius:18px;padding:28px;box-shadow:0 12px 40px rgba(0,0,0,.35)}
h1{font-size:20px;margin:0 0 24px;text-align:center;color:#38bdf8}
.row{display:flex;align-items:center;justify-content:space-between;padding:14px 16px;background:#0f2027;border-radius:12px;margin-bottom:12px}
.label{font-size:15px;color:#a8b6c8}.value{font-size:32px;font-weight:600;color:#67e8f9}
.value small{font-size:15px;color:#94a3b8;margin-left:4px}
.status{text-align:center;font-size:13px;margin-top:14px;color:#94a3b5}
.status.ok{color:#4ade80}.status.err{color:#f87171}
.meta{text-align:center;font-size:12px;color:#64748b;margin-top:20px}
a{color:#38bdf8;text-decoration:none}
</style>
</head>
<body>
<div class="card">
<h1>DHT11 温湿度监控</h1>
<div class="row"><span class="label">温度</span><span class="value"><span id="temp">--</span><small> °C</small></span></div>
<div class="row"><span class="label">湿度</span><span class="value"><span id="hum">--</span><small> %</small></span></div>
<div class="status" id="status">正在读取传感器...</div>
<div class="meta">每 2 秒自动刷新 · <a href="/config">WiFi 设置</a></div>
</div>
<script>
function update(){
 fetch('/api').then(function(r){return r.json()}).then(function(d){
  document.getElementById('temp').textContent = d.ok ? Number(d.temperature).toFixed(1) : '--';
  document.getElementById('hum').textContent  = d.ok ? Number(d.humidity).toFixed(1)  : '--';
  var s=document.getElementById('status');
  s.textContent = d.ok ? ('更新于 '+new Date().toLocaleTimeString()) : ('读取失败：'+d.message);
  s.className = d.ok ? 'status ok' : 'status err';
 }).catch(function(){ 
  var s=document.getElementById('status'); s.textContent='连接断开'; s.className='status err';
 });
}
update(); setInterval(update,2000);
</script>
</body>
</html>
)rawliteral";

const char PAGE_CONFIG[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang="zh-CN">
<head><meta charset="UTF-8"><meta name="viewport" content="width=device-width, initial-scale=1">
<title>WiFi 设置</title>
<style>body{font-family:system-ui,sans-serif;background:#0f172a;color:#e2e8f0;margin:0;padding:30px}
.card{max-width:420px;margin:auto;background:#1e293b;padding:26px;border-radius:14px}
h1{font-size:20px;margin-top:0}label{display:block;margin:14px 0 6px;font-size:14px}
input{width:100%;padding:10px;border-radius:8px;border:1px solid #475569;background:#0f172a;color:#fff;box-sizing:border-box}
button{margin-top:20px;width:100%;padding:11px;background:#0284c7;color:#fff;border:0;border-radius:8px;font-size:15px;cursor:pointer}
a{color:#38bdf8;font-size:13px;display:inline-block;margin-top:16px}
p{font-size:13px;color:#94a3b8;line-height:1.6}</style>
</head><body><div class="card">
<h1>WiFi 设置</h1>
<p>填写家里 WiFi，保存后开发板会重启并连接。若连不上，会自动开启热点 <b>DHT11-Monitor</b>（密码 12345678），届时再连热点回来设置。</p>
<form action="/save" method="POST">
<label>WiFi 名称 (SSID)</label><input name="ssid" maxlength="31" value="">
<label>WiFi 密码</label><input name="pass" type="password" maxlength="63" value="">
<button type="submit">保存并重启</button>
</form>
<a href="/">返回监控页</a>
<form action="/reset" method="POST"><button style="background:#475569">清除 WiFi 配置</button></form>
</div></body></html>
)rawliteral";

/* ---------------- 请求处理 ---------------- */
void handleRoot() {
  server.send_P(200, "text/html", PAGE_MAIN);
}

void handleConfig() {
  server.send_P(200, "text/html", PAGE_CONFIG);
}

void handleApi() {
  String json = "{";
  json += "\"ok\":";
  json += (isnan(lastTemp) || isnan(lastHum)) ? "false" : "true";
  json += ",\"temperature\":";
  json += isnan(lastTemp) ? "null" : String(lastTemp, 1);
  json += ",\"humidity\":";
  json += isnan(lastHum) ? "null" : String(lastHum, 1);
  json += ",\"message\":\"";
  json += (isnan(lastTemp) || isnan(lastHum)) ? "传感器读数无效" : "";
  json += "\",\"mode\":\"" + netMode + "\",\"ip\":\"" + devIP + "\"";
  json += "}";
  server.send(200, "application/json", json);
}

void handleSave() {
  memset(&cfg, 0, sizeof(cfg));
  strcpy(cfg.magic, CFG_MAGIC);
  strncpy(cfg.ssid, server.arg("ssid").c_str(), sizeof(cfg.ssid) - 1);
  strncpy(cfg.pass, server.arg("pass").c_str(), sizeof(cfg.pass) - 1);
  saveConfig();
  server.send(200, "text/html", "<meta charset='utf-8'><h2>已保存，正在重启...</h2><p>稍等片刻后重新打开本页。</p>");
  delay(400);
  ESP.restart();
}

void handleReset() {
  memset(&cfg, 0, sizeof(cfg));
  saveConfig();
  server.send(200, "text/html", "<meta charset='utf-8'><h2>配置已清除，正在重启...</h2>");
  delay(400);
  ESP.restart();
}

/* ---------------- 初始化 ---------------- */
void setup() {
  Serial.begin(115200);
  delay(200);
  Serial.println("\n========== ESP8266 + DHT11 温湿度监控 ==========");
  dht.begin();
  pinMode(LED_PIN, OUTPUT);
  ledWrite(false);
  loadConfig();

  if (cfg.ssid[0] != '\0') {
    Serial.printf("正在连接 WiFi: %s\n", cfg.ssid);
    WiFi.mode(WIFI_STA);
    WiFi.begin(cfg.ssid, cfg.pass);
    unsigned long start = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - start < 15000) {
      delay(300);
      Serial.print(".");
    }
    Serial.println();
  }

  if (WiFi.status() == WL_CONNECTED) {
    wifiOk = true;
    netMode = "STA";
    devIP = WiFi.localIP().toString();
    MDNS.begin("dht11");
    Serial.print("WiFi 已连接！浏览器打开: http://");
    Serial.println(devIP);
    Serial.println("或 http://dht11.local");
  } else {
    WiFi.mode(WIFI_AP);
    WiFi.softAP("DHT11-Monitor", "12345678");
    netMode = "AP";
    devIP = WiFi.softAPIP().toString();
    Serial.println("未连接 WiFi，已开启热点 DHT11-Monitor (密码 12345678)");
    Serial.print("电脑/手机连上该热点后打开: http://");
    Serial.println(devIP);
  }

  server.on("/", handleRoot);
  server.on("/api", handleApi);
  server.on("/config", handleConfig);
  server.on("/save", HTTP_POST, handleSave);
  server.on("/reset", HTTP_POST, handleReset);
  server.onNotFound([]() { server.sendHeader("Location", "/"); server.send(302); });
  server.begin();
  Serial.println("HTTP 服务已启动");
  readSensor();
}

void loop() {
  server.handleClient();
  if (wifiOk) MDNS.update();
  if (millis() - lastRead >= 2000) {
    lastRead = millis();
    readSensor();
  }
  updateLed();
}
