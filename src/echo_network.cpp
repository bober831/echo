#include "echo_network.h"

#include <WiFi.h>
#include <WebServer.h>
#include <NimBLEDevice.h>
#include <Preferences.h>

namespace {
WebServer server(80);

String apSsid;
String apPassword;
bool bleReady = false;
bool bleScanBusy = false;

String jsonEscape(const String& input) {
  String out;
  out.reserve(input.length() + 8);
  for (size_t i = 0; i < input.length(); ++i) {
    const char c = input[i];
    if (c == '"' || c == '\\') {
      out += '\\';
      out += c;
    } else if (c == '\n') {
      out += F("\\n");
    } else if (c == '\r') {
      out += F("\\r");
    } else if ((uint8_t)c >= 0x20) {
      out += c;
    }
  }
  return out;
}

String loadOrCreatePassword() {
  Preferences p;
  p.begin("echo-net", false);
  String pw = p.getString("ap_pw", "");
  if (pw.length() < 8) {
    static const char chars[] = "abcdefghjkmnpqrstuvwxyz23456789";
    pw = "";
    for (int i = 0; i < 10; ++i) pw += chars[esp_random() % (sizeof(chars) - 1)];
    p.putString("ap_pw", pw);
  }
  p.end();
  return pw;
}

void sendJson(int status, const String& body) {
  server.sendHeader("Cache-Control", "no-store");
  server.send(status, "application/json; charset=utf-8", body);
}

String wifiStatusJson() {
  String out = F("{\"ap\":{\"ssid\":\"");
  out += jsonEscape(apSsid);
  out += F("\",\"ip\":\"");
  out += WiFi.softAPIP().toString();
  out += F("\"},\"station\":{\"connected\":");
  out += (WiFi.status() == WL_CONNECTED ? F("true") : F("false"));
  out += F(",\"ssid\":\"");
  if (WiFi.status() == WL_CONNECTED) out += jsonEscape(WiFi.SSID());
  out += F("\",\"ip\":\"");
  if (WiFi.status() == WL_CONNECTED) out += WiFi.localIP().toString();
  out += F("\",\"rssi\":");
  out += (WiFi.status() == WL_CONNECTED ? String(WiFi.RSSI()) : String(0));
  out += F("}}");
  return out;
}

void handleRoot() {
  static const char PAGE[] PROGMEM = R"HTML(
<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>ECHO OS · FLUX1</title>
<style>
:root{color-scheme:dark;--bg:#090d12;--panel:#121b24;--line:#243544;--accent:#42e5d1;--text:#e8f0f5;--muted:#91a4b2}
*{box-sizing:border-box}body{margin:0;background:var(--bg);color:var(--text);font:15px system-ui,sans-serif}
main{max-width:760px;margin:auto;padding:22px}.top{display:flex;justify-content:space-between;align-items:center;margin-bottom:20px}
h1{font-size:22px;margin:0;color:var(--accent)}h2{font-size:16px;margin:0 0 12px}
.card{background:var(--panel);border:1px solid var(--line);border-radius:16px;padding:16px;margin:12px 0}
button{background:var(--accent);color:#061411;border:0;border-radius:10px;padding:10px 14px;font-weight:700}
input{width:100%;margin:6px 0 12px;padding:12px;border-radius:9px;border:1px solid var(--line);background:#080e14;color:var(--text)}
small,.muted{color:var(--muted)}pre{white-space:pre-wrap;overflow-wrap:anywhere;color:var(--accent)}
.row{display:flex;gap:8px;flex-wrap:wrap;align-items:center}.row button{flex:1}
</style>
</head>
<body><main>
<div class="top"><h1>ECHO OS</h1><small>FLUX1 · Stage 1</small></div>
<section class="card"><h2>Device status</h2><pre id="status">Loading…</pre><button onclick="refresh()">Refresh</button></section>
<section class="card"><h2>Wi-Fi networks</h2><button onclick="scanWifi()">Scan nearby networks</button><div id="wifi" class="muted">No scan yet.</div></section>
<section class="card"><h2>Connect to your network</h2>
<label>Network name (SSID)<input id="ssid" autocomplete="off"></label>
<label>Password<input id="password" type="password" autocomplete="off"></label>
<button onclick="connectWifi()">Connect</button><p id="connectResult" class="muted"></p></section>
<section class="card"><h2>Bluetooth LE</h2><button onclick="scanBle()">Scan nearby BLE devices</button><div id="ble" class="muted">No scan yet.</div></section>
<p class="muted">Local device interface. Only scan devices and networks where you have permission.</p>
</main>
<script>
async function api(path,options){const r=await fetch(path,options);return await r.json()}
async function refresh(){try{document.getElementById('status').textContent=JSON.stringify(await api('/api/status'),null,2)}catch(e){document.getElementById('status').textContent='Connection error'}}
async function scanWifi(){const el=document.getElementById('wifi');el.textContent='Scanning…';try{const d=await api('/api/wifi/scan');el.innerHTML=d.networks.map(n=>`<div class="card"><b>${escapeHtml(n.ssid||'(hidden)')}</b><br><small>RSSI ${n.rssi} dBm · CH ${n.channel} · ${escapeHtml(n.security)}</small><br><button data-ssid="${escapeHtml(n.ssid)}" onclick="document.getElementById('ssid').value=this.dataset.ssid">Select</button></div>`).join('')||'No networks found'}catch(e){el.textContent='Scan failed'}}
async function connectWifi(){const p=new URLSearchParams();p.set('ssid',document.getElementById('ssid').value);p.set('password',document.getElementById('password').value);const el=document.getElementById('connectResult');el.textContent='Connecting…';try{const d=await api('/api/wifi/connect',{method:'POST',headers:{'Content-Type':'application/x-www-form-urlencoded'},body:p});el.textContent=d.message;refresh()}catch(e){el.textContent='Connection request failed'}}
async function scanBle(){const el=document.getElementById('ble');el.textContent='Scanning…';try{const d=await api('/api/ble/scan');el.innerHTML=d.devices.map(x=>`<div class="card"><b>${escapeHtml(x.name||'Unnamed device')}</b><br><small>${escapeHtml(x.address)} · RSSI ${x.rssi} dBm</small></div>`).join('')||'No BLE devices found'}catch(e){el.textContent='BLE scan failed'}}
function escapeHtml(s){return String(s).replace(/[&<>"']/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;',"'":'&#39;'}[c]))}
refresh();
</script></body></html>
)HTML";
  server.send(200, "text/html; charset=utf-8", PAGE);
}

void handleStatus() {
  sendJson(200, wifiStatusJson());
}

void handleWifiScan() {
  const int count = WiFi.scanNetworks(false, true, false, 250);
  String out = F("{\"networks\":[");
  for (int i = 0; i < count; ++i) {
    if (i) out += ',';
    String security = (WiFi.encryptionType(i) == WIFI_AUTH_OPEN) ? "Open" : "Secured";
    out += F("{\"ssid\":\"");
    out += jsonEscape(WiFi.SSID(i));
    out += F("\",\"rssi\":");
    out += String(WiFi.RSSI(i));
    out += F(",\"channel\":");
    out += String(WiFi.channel(i));
    out += F(",\"security\":\"");
    out += security;
    out += F("\"}");
  }
  out += F("]}");
  WiFi.scanDelete();
  sendJson(200, out);
}

void handleWifiConnect() {
  if (!server.hasArg("ssid")) {
    sendJson(400, F("{\"ok\":false,\"message\":\"SSID is required\"}"));
    return;
  }
  String ssid = server.arg("ssid");
  String password = server.arg("password");
  if (ssid.length() == 0) {
    sendJson(400, F("{\"ok\":false,\"message\":\"SSID is empty\"}"));
    return;
  }

  WiFi.mode(WIFI_AP_STA);
  WiFi.begin(ssid.c_str(), password.c_str());

  const uint32_t started = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - started < 9000) {
    delay(100);
    yield();
  }

  if (WiFi.status() == WL_CONNECTED) {
    sendJson(200, F("{\"ok\":true,\"message\":\"Connected. Web UI remains available through the ECHO access point.\"}"));
  } else {
    sendJson(200, F("{\"ok\":false,\"message\":\"Connection not established. Check the password and signal.\"}"));
  }
}

void handleBleScan() {
  if (!bleReady || bleScanBusy) {
    sendJson(503, F("{\"devices\":[],\"error\":\"BLE is unavailable or busy\"}"));
    return;
  }

  bleScanBusy = true;
  NimBLEScan* scan = NimBLEDevice::getScan();
  scan->setActiveScan(false);
  scan->setInterval(100);
  scan->setWindow(80);

  NimBLEScanResults results = scan->getResults(4000, false);
  String out = F("{\"devices\":[");
  const int count = results.getCount();
  for (int i = 0; i < count; ++i) {
    const NimBLEAdvertisedDevice* device = results.getDevice(i);
    if (!device) continue;
    if (out[out.length() - 1] != '[') out += ',';
    out += F("{\"name\":\"");
    out += jsonEscape(device->haveName() ? String(device->getName().c_str()) : String(""));
    out += F("\",\"address\":\"");
    out += device->getAddress().toString().c_str();
    out += F("\",\"rssi\":");
    out += String(device->getRSSI());
    out += '}';
  }
  out += F("]}");
  scan->clearResults();
  bleScanBusy = false;
  sendJson(200, out);
}
} // namespace

void echoNetworkBegin() {
  const uint64_t mac = ESP.getEfuseMac();
  char suffix[7];
  snprintf(suffix, sizeof(suffix), "%06llX", (unsigned long long)(mac & 0xFFFFFFULL));
  apSsid = String("ECHO-FLUX-") + suffix;
  apPassword = loadOrCreatePassword();

  bootMark("net wifi mode");
  WiFi.mode(WIFI_AP_STA);
  WiFi.setSleep(false);
  bootMark("net softap");
  const bool apStarted = WiFi.softAP(apSsid.c_str(), apPassword.c_str());
  Serial.println("[ECHO] step: wifi ok");

  bootMark("net ble init");
  NimBLEDevice::init("ECHO-FLUX");
  bleReady = true;
  Serial.println("[ECHO] step: ble ok");

  bootMark("net server");
  server.on("/", HTTP_GET, handleRoot);
  server.on("/api/status", HTTP_GET, handleStatus);
  server.on("/api/wifi/scan", HTTP_GET, handleWifiScan);
  server.on("/api/wifi/connect", HTTP_POST, handleWifiConnect);
  server.on("/api/ble/scan", HTTP_GET, handleBleScan);
  server.onNotFound([]() {
    sendJson(404, F("{\"error\":\"not found\"}"));
  });
  server.begin();

  Serial.printf("[ECHO] AP: %s\n", apStarted ? "started" : "failed");
  Serial.printf("[ECHO] SSID: %s\n", apSsid.c_str());
  Serial.printf("[ECHO] Password: %s\n", apPassword.c_str());
  Serial.printf("[ECHO] Web UI: http://%s/\n", WiFi.softAPIP().toString().c_str());
}

void echoNetworkLoop() {
  server.handleClient();
}

String echoNetworkApSsid() { return apSsid; }
String echoNetworkApPassword() { return apPassword; }
String echoNetworkApIp() { return WiFi.softAPIP().toString(); }
