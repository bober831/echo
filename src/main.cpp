// echo firmware (beta) — FLUX1 V1.0 — версия 0.1-beta
// Экран: ST7789 240x135.
// Пины: include/flux1_pins.h.
// Wi-Fi/Bluetooth: include/echo_network.h + src/echo_network.cpp.

#include <Arduino.h>
#include <SPI.h>
#include <SD.h>
#include <Preferences.h>
#include <esp_system.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ST7789.h>
#include "flux1_pins.h"
#include "echo_network.h"

// ---------- Диагностика загрузки ----------
// Последний этап хранится в RTC-памяти и переживает перезагрузку.
RTC_NOINIT_ATTR uint32_t stageMagic;
RTC_NOINIT_ATTR char lastStage[24];
bool netOn = true;

void bootMark(const char* s) {
  stageMagic = 0xEC40;
  strncpy(lastStage, s, sizeof(lastStage) - 1);
  lastStage[sizeof(lastStage) - 1] = 0;
  Serial.printf("[BOOT] %s\n", s);
}

// ---------- Экран ----------
#define SCREEN_W 240
#define SCREEN_H 135
Adafruit_ST7789 tft(&SPI, PIN_TFT_CS, PIN_TFT_DC, PIN_TFT_RST);

// ---------- Цвета ----------
static const uint16_t C_BG     = 0x0841;
static const uint16_t C_PANEL  = 0x18E3;
static const uint16_t C_ACCENT = 0x07FF;
static const uint16_t C_TEXT   = 0xFFFF;
static const uint16_t C_DIM    = 0x7BEF;
static const uint16_t C_WARN   = 0xFD20;

// ---------- Кнопки ----------
enum Btn { B_NONE, B_UP, B_DOWN, B_LEFT, B_RIGHT, B_OK, B_BACK };
struct BtnState { uint8_t pin; bool last; uint32_t t; };
BtnState btns[] = {
  {PIN_BTN_UP, true, 0}, {PIN_BTN_DOWN, true, 0}, {PIN_BTN_LEFT, true, 0},
  {PIN_BTN_RIGHT, true, 0}, {PIN_BTN_CENTER, true, 0}, {PIN_BTN_F2, true, 0},
};
const Btn btnMap[] = {B_UP, B_DOWN, B_LEFT, B_RIGHT, B_OK, B_BACK};

Btn readButton() {
  for (size_t i = 0; i < sizeof(btns) / sizeof(btns[0]); i++) {
    bool now = digitalRead(btns[i].pin);
    if (btns[i].last && !now && millis() - btns[i].t > 150) {
      btns[i].last = now;
      btns[i].t = millis();
      return btnMap[i];
    }
    btns[i].last = now;
  }
  return B_NONE;
}

// ---------- Настройки ----------
Preferences prefs;
struct Settings { uint8_t brightness = 200; bool beep = true; };
Settings cfg;

void loadSettings() {
  prefs.begin("flux1", true);
  cfg.brightness = prefs.getUChar("bright", 200);
  cfg.beep = prefs.getBool("beep", true);
  prefs.end();
}
void saveSettings() {
  prefs.begin("flux1", false);
  prefs.putUChar("bright", cfg.brightness);
  prefs.putBool("beep", cfg.beep);
  prefs.end();
}

void setBrightness(uint8_t v) {
  cfg.brightness = v;
  ledcWrite(0, v);
}
void beep(uint16_t freq, uint16_t ms) {
  if (!cfg.beep) return;
  ledcWriteTone(2, freq);
  delay(ms);
  ledcWriteTone(2, 0);
}

// ---------- UI-примитивы ----------
void drawHeader(const char* title) {
  tft.fillRect(0, 0, SCREEN_W, 22, C_PANEL);
  tft.setTextColor(C_ACCENT);
  tft.setTextSize(2);
  tft.setCursor(8, 3);
  tft.print(title);
}
void drawFooter(const char* hint) {
  tft.fillRect(0, SCREEN_H - 16, SCREEN_W, 16, C_PANEL);
  tft.setTextSize(1);
  tft.setTextColor(C_DIM);
  tft.setCursor(6, SCREEN_H - 12);
  tft.print(hint);
}

// ---------- Экраны ----------
enum Screen { S_MENU, S_FILES, S_SETTINGS, S_INFO };
Screen screen = S_MENU;
bool needRedraw = true;

const char* menuItems[] = {"Файлы SD", "Настройки", "Система"};
const uint8_t MENU_COUNT = 3;
uint8_t menuSel = 0;

void drawMenu() {
  tft.fillScreen(C_BG);
  drawHeader("echo");
  for (uint8_t i = 0; i < MENU_COUNT; i++) {
    int y = 30 + i * 30;
    bool sel = i == menuSel;
    tft.fillRoundRect(10, y, SCREEN_W - 20, 24, 6, sel ? C_ACCENT : C_PANEL);
    tft.setTextSize(2);
    tft.setTextColor(sel ? C_BG : C_TEXT);
    tft.setCursor(20, y + 4);
    tft.print(menuItems[i]);
  }
  drawFooter("вверх/вниз: выбор   OK: открыть");
}

// ---------- Файловый менеджер ----------
#define MAX_FILES 64
String fileNames[MAX_FILES];
uint32_t fileSizes[MAX_FILES];
bool fileIsDir[MAX_FILES];
uint8_t fileCount = 0;
uint8_t fileSel = 0;
uint8_t fileTop = 0;
const uint8_t FILE_ROWS = 4;
bool sdOk = false;

void loadDirectory() {
  fileCount = 0;
  File root = SD.open("/");
  if (!root) return;
  File f = root.openNextFile();
  while (f && fileCount < MAX_FILES) {
    fileNames[fileCount] = String(f.name());
    fileSizes[fileCount] = f.isDirectory() ? 0 : f.size();
    fileIsDir[fileCount] = f.isDirectory();
    fileCount++;
    f.close();
    f = root.openNextFile();
  }
  root.close();
  fileSel = 0;
  fileTop = 0;
}

void drawFiles() {
  tft.fillScreen(C_BG);
  drawHeader("SD-карта");
  if (!sdOk) {
    tft.setTextSize(2);
    tft.setTextColor(C_WARN);
    tft.setCursor(10, 50);
    tft.print("SD не найдена");
    drawFooter("влево: назад");
    return;
  }
  if (fileCount == 0) {
    tft.setTextSize(2);
    tft.setTextColor(C_DIM);
    tft.setCursor(10, 50);
    tft.print("Пусто");
  }
  for (uint8_t row = 0; row < FILE_ROWS; row++) {
    uint8_t idx = fileTop + row;
    if (idx >= fileCount) break;
    int y = 26 + row * 22;
    bool sel = idx == fileSel;
    tft.fillRoundRect(4, y, SCREEN_W - 8, 20, 4, sel ? C_ACCENT : C_PANEL);
    tft.setTextSize(1);
    tft.setTextColor(sel ? C_BG : C_TEXT);
    tft.setCursor(10, y + 6);
    String name = fileNames[idx];
    if (name.length() > 24) name = name.substring(0, 23) + "~";
    tft.print(fileIsDir[idx] ? "[" : "");
    tft.print(name);
    tft.print(fileIsDir[idx] ? "]" : "");
    if (!fileIsDir[idx]) {
      char buf[16];
      snprintf(buf, sizeof(buf), "%lu KB", (unsigned long)(fileSizes[idx] / 1024));
      tft.setCursor(SCREEN_W - 60, y + 6);
      tft.print(buf);
    }
  }
  drawFooter("вверх/вниз  OK: открыть  влево: назад");
}

// ---------- Настройки ----------
const uint8_t SET_COUNT = 3;
uint8_t setSel = 0;

void drawSettings() {
  tft.fillScreen(C_BG);
  drawHeader("Настройки");
  int y = 34;
  tft.setTextSize(2);
  tft.setTextColor(setSel == 0 ? C_ACCENT : C_TEXT);
  tft.setCursor(10, y);
  tft.print("Яркость: ");
  tft.print(cfg.brightness * 100 / 255);
  tft.print("%");
  y += 34;
  tft.setTextColor(setSel == 1 ? C_ACCENT : C_TEXT);
  tft.setCursor(10, y);
  tft.print("Звук: ");
  tft.print(cfg.beep ? "вкл" : "выкл");
  y += 34;
  tft.setTextColor(setSel == 2 ? C_ACCENT : C_TEXT);
  tft.setCursor(10, y);
  tft.print("< Назад");
  drawFooter("влево/вправо: изменить  OK на «Назад»");
}

// ---------- Система ----------
void drawInfo() {
  tft.fillScreen(C_BG);
  drawHeader("Система");
  tft.setTextSize(1);
  tft.setTextColor(C_TEXT);
  char buf[64];
  tft.setCursor(8, 30);
  snprintf(buf, sizeof(buf), "Чип: ESP32-S3  %lu MHz", (unsigned long)getCpuFrequencyMhz());
  tft.print(buf);
  tft.setCursor(8, 46);
  snprintf(buf, sizeof(buf), "Heap свободно: %lu KB", (unsigned long)(ESP.getFreeHeap() / 1024));
  tft.print(buf);
  tft.setCursor(8, 62);
  snprintf(buf, sizeof(buf), "PSRAM свободно: %lu KB", (unsigned long)(ESP.getFreePsram() / 1024));
  tft.print(buf);
  tft.setCursor(8, 78);
  if (sdOk) snprintf(buf, sizeof(buf), "SD: %llu MB", SD.totalBytes() / (1024ULL * 1024ULL));
  else snprintf(buf, sizeof(buf), "SD: не найдена");
  tft.print(buf);
  tft.setCursor(8, 94);
  snprintf(buf, sizeof(buf), "Wi-Fi: %s", echoNetworkApSsid().c_str());
  tft.print(buf);
  tft.setCursor(8, 108);
  tft.print("Web: ");
  tft.print(echoNetworkApIp());
  tft.print("  Key: ");
  tft.print(echoNetworkApPassword());
  drawFooter("OK или влево: назад");
}

// ---------- Обработка ввода ----------
void handleMenu(Btn b) {
  if (b == B_UP) menuSel = (menuSel + MENU_COUNT - 1) % MENU_COUNT;
  else if (b == B_DOWN) menuSel = (menuSel + 1) % MENU_COUNT;
  else if (b == B_OK) {
    beep(1800, 30);
    if (menuSel == 0) { loadDirectory(); screen = S_FILES; }
    else if (menuSel == 1) screen = S_SETTINGS;
    else screen = S_INFO;
  }
  needRedraw = true;
}
void handleFiles(Btn b) {
  if (b == B_UP && fileSel > 0) {
    fileSel--;
    if (fileSel < fileTop) fileTop = fileSel;
  } else if (b == B_DOWN && fileSel + 1 < fileCount) {
    fileSel++;
    if (fileSel >= fileTop + FILE_ROWS) fileTop = fileSel - FILE_ROWS + 1;
  } else if (b == B_LEFT || b == B_BACK) screen = S_MENU;
  needRedraw = true;
}
void handleSettings(Btn b) {
  if (b == B_UP && setSel > 0) setSel--;
  else if (b == B_DOWN && setSel + 1 < SET_COUNT) setSel++;
  else if (setSel == 2 && (b == B_OK || b == B_LEFT || b == B_BACK)) screen = S_MENU;
  else if (setSel < 2 && (b == B_LEFT || b == B_RIGHT || b == B_OK)) {
    if (setSel == 0) {
      int step = (b == B_LEFT) ? -25 : 25;
      int v = constrain((int)cfg.brightness + step, 25, 255);
      setBrightness(v);
    } else cfg.beep = !cfg.beep;
    saveSettings();
  }
  needRedraw = true;
}
void handleInfo(Btn b) {
  if (b == B_BACK || b == B_OK || b == B_LEFT) screen = S_MENU;
  needRedraw = true;
}

// ---------- Инициализация ----------
void setup() {
  Serial.begin(115200);
  const esp_reset_reason_t rr = esp_reset_reason();
  char prevStage[24] = "?";
  if (stageMagic == 0xEC40) { memcpy(prevStage, lastStage, sizeof(prevStage)); prevStage[23] = 0; }
  bootMark("start");

  for (auto& bs : btns) {
    pinMode(bs.pin, INPUT_PULLUP);
    bs.last = true;
    bs.t = 0;
  }

  // SPI-шина дисплея и SD: MOSI/SCK общие, MISO используется SD.
  SPI.begin(PIN_TFT_SCK, PIN_SD_MISO, PIN_TFT_MOSI, -1);

  ledcSetup(0, 5000, 8);
  ledcAttachPin(PIN_TFT_BL, 0);
  // Зуммер на канале 2: каналы 0 и 1 делят один таймер, и тон ломал бы подсветку.
  ledcSetup(2, 2000, 8);
  ledcAttachPin(PIN_BUZZER, 2);

  bootMark("settings");
  loadSettings();
  setBrightness(cfg.brightness);

  bootMark("tft init");
  tft.init(SCREEN_H, SCREEN_W);
  tft.setRotation(1);
  tft.fillScreen(C_BG);
  tft.setTextColor(C_ACCENT);
  tft.setTextSize(3);
  tft.setCursor(40, 50);
  tft.print("echo");

  // Если прошлый запуск закончился сбоем, показываем причину и отключаем сеть.
  if (rr != ESP_RST_POWERON && rr != ESP_RST_SW && rr != ESP_RST_USB && rr != ESP_RST_DEEPSLEEP) {
    const char* name = "other";
    if (rr == ESP_RST_BROWNOUT) name = "BROWNOUT";
    else if (rr == ESP_RST_PANIC) name = "PANIC";
    else if (rr == ESP_RST_INT_WDT) name = "INT WDT";
    else if (rr == ESP_RST_TASK_WDT) name = "TASK WDT";
    else if (rr == ESP_RST_WDT) name = "WDT";
    if (rr == ESP_RST_BROWNOUT || rr == ESP_RST_PANIC || rr == ESP_RST_INT_WDT ||
        rr == ESP_RST_TASK_WDT || rr == ESP_RST_WDT) netOn = false;
    tft.fillScreen(C_BG);
    tft.setTextColor(C_WARN);
    tft.setTextSize(2);
    tft.setCursor(4, 10);  tft.print("RESET:");
    tft.setCursor(4, 34);  tft.print(name);
    tft.setCursor(4, 64);  tft.print("stage:");
    tft.setCursor(4, 88);  tft.print(prevStage);
    tft.setTextSize(1);
    tft.setCursor(4, 120); tft.print(netOn ? "net: on" : "net: OFF (safe mode)");
    delay(6000);
    tft.fillScreen(C_BG);
    tft.setTextColor(C_ACCENT);
    tft.setTextSize(3);
    tft.setCursor(40, 50);
    tft.print("echo");
  }

  // SD остаётся необязательной: устройство запускается и без карты.
  bootMark("sd");
  sdOk = SD.begin(PIN_SD_CS, SPI, 10000000);
  Serial.printf("SD: %s\n", sdOk ? "ok" : "not found");

  // Запускаем точку доступа ECHO и пассивное сканирование BLE.
  if (netOn) echoNetworkBegin();
  bootMark("net done");

  bootMark("beep");
  beep(2400, 60);
  delay(600);
  bootMark("loop");
  needRedraw = true;
}

void loop() {
  // Обслуживание локального веб-интерфейса ECHO.
  if (netOn) echoNetworkLoop();

  Btn b = readButton();
  if (b != B_NONE) {
    beep(1200, 15);
    switch (screen) {
      case S_MENU:     handleMenu(b); break;
      case S_FILES:    handleFiles(b); break;
      case S_SETTINGS: handleSettings(b); break;
      case S_INFO:     handleInfo(b); break;
    }
  }

  if (needRedraw) {
    switch (screen) {
      case S_MENU:     drawMenu(); break;
      case S_FILES:    drawFiles(); break;
      case S_SETTINGS: drawSettings(); break;
      case S_INFO:     drawInfo(); break;
    }
    needRedraw = false;
  }
  delay(10);
}
