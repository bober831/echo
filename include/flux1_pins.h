// FLUX1 V1.0 — ESP32-S3-WROOM-1 N16R8
// Источник: принципиальная схема FLUX1 V1.0 (проверено по увеличенным участкам).
// Расхождения с таблицей продавца отмечены в комментариях.
#pragma once

// --- Дисплей (SPI) ---
#define PIN_TFT_BL     6
#define PIN_TFT_CS     7
#define PIN_TFT_DC     15
#define PIN_TFT_RST    16
#define PIN_TFT_MOSI   17   // общая линия с SD_MOSI
#define PIN_TFT_SCK    18   // общая линия с SD_SCK

// --- microSD ---
#define PIN_SD_CS      3
#define PIN_SD_MISO    8
#define PIN_SD_MOSI    17   // на схеме = TFT_MOSI (в таблице продавца ошибочно 12)
#define PIN_SD_SCK     18   // на схеме = TFT_SCK  (в таблице продавца ошибочно 13)
#define PIN_SD_DETECT  10   // подпись на схеме SD_INMP, назначение уточнить

// --- Радио: общая SPI-шина ---
#define PIN_RF_MISO    11
#define PIN_RF_MOSI    12
#define PIN_RF_SCK     13
// CC1101 (U6, A07-S433A10S2a, 433 МГц)
#define PIN_CC1101_CSN   46
#define PIN_CC1101_GDO0  9
// NRF24L01 (U5, A01-S2G4A20S2a, 2.4 ГГц)
#define PIN_NRF_CSN      14
#define PIN_NRF_CE       21
// IRQ обоих модулей на схеме не подключён (крест)

// --- ИК ---
#define PIN_IR_RX      4
#define PIN_IR_TX      5

// --- Зуммер (через MOSFET Q6, резистор R36) ---
#define PIN_BUZZER     42   // подпись G42

// --- Кнопки ---
#define PIN_BTN_UP     41
#define PIN_BTN_DOWN   40
#define PIN_BTN_LEFT   39
#define PIN_BTN_RIGHT  38
#define PIN_BTN_CENTER 1    // подпись F1 (SW13)
#define PIN_BTN_F2     2    // подпись F2; на схеме без переключателя, только подтяжка R3/R4 + C3
#define PIN_BOOT       0

// --- USB ---
#define PIN_USB_DM     19
#define PIN_USB_DP     20

// --- UART (экспансион-порт) ---
#define PIN_UART_TX    43   // TXD0; на схеме метка TX (в таблице продавца перепутано с RX)
#define PIN_UART_RX    44   // RXD0; на схеме метка RX

// --- I2C (CN3) ---
#define PIN_I2C_SDA    47
#define PIN_I2C_SCL    48

// --- Светодиод ---
#define PIN_LED        45   // strapping-пин, учитывать при загрузке

// --- Не использовать ---
// GPIO 35, 36, 37 — PSRAM в N16R8 (на схеме перечёркнуты)
