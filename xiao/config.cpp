#include "config.h"

// ================= Network Credentials (AP Mode) =================
const char *SSID = "SANKET (stress analysis device)";
const char *PASSWORD = "Sanket4210";
const char *UDP_HOST = "192.168.4.255";
const uint16_t UDP_PORT = 4210;

// ================= Pins =================
const uint8_t BUTTON_PIN = D1;
const uint8_t SD_CS_PIN = D2;
const uint8_t GSR_PIN = A3;
const uint8_t EMG_PIN = A0;
const uint8_t BUZZER_PIN = D6;

// ================= Timing =================
const uint32_t SAMPLE_INTERVAL_US = 1818;
