#ifndef GLOBALS_H
#define GLOBALS_H

#include <Arduino.h>
#include <PCF8563.h>
#include <SdFat.h>
#include <U8x8lib.h>
#include <WiFi.h>
#include <WiFiUdp.h>
#include <Wire.h>

#include "ICM20600.h"
#include "MAX30105.h"
#include "heartRate.h"
#include "config.h"

// ================= Global Drivers =================
extern U8X8_SSD1306_128X64_NONAME_HW_I2C u8x8;
extern ICM20600 icm20600;
extern MAX30105 particleSensor;
extern PCF8563 pcf;
extern WiFiUDP udpClient;

extern SdFat sd;
extern FsFile binFile;

// ================= Hardware Timer =================
extern hw_timer_t *sampleTimer;

// ================= Shared State =================
extern volatile SystemState_t systemState;
extern volatile bool sdInitialized;
extern volatile bool wifiConnected;
extern volatile uint32_t totalPacketsLogged;
extern volatile uint32_t totalPacketsStreamed;
extern volatile uint64_t recordingStartMs;

extern volatile bool convertToCSVChoice;
extern volatile int convertProgress;
extern char finalBinFilename[128];

// SD stats variables (cached to prevent I2C/SPI latency spikes during loops)
extern volatile uint32_t sdFreeSpaceMB;
extern volatile uint32_t sdBinFileCount;

// Cached IMU values (updated by fast sensor, read by OLED)
extern volatile int16_t accX, accY, accZ;
extern volatile int16_t gyroX, gyroY, gyroZ;

// HR values (updated by HR task on Core 0, read by fast sensor)
extern volatile float beatsPerMinute;
extern volatile int beatAvg;
extern volatile long irValue;

// ADC values
extern volatile int gsrRaw;
extern volatile int emgRaw;

// UI state
extern volatile uint8_t currentPage;
extern volatile bool pageChanged;

// Diagnostics — real-time Hz tracking
extern volatile uint32_t actualSampleCount;
extern volatile float actualHz;

// ================= FreeRTOS Sync =================
extern xSemaphoreHandle xI2CMutex;
extern xSemaphoreHandle xStateMutex;
extern QueueHandle_t xBuzzerQueue;
extern CircularBuffer_t circBuffer;

// ================= Task Handles =================
extern TaskHandle_t xFastSensorTaskHandle;
extern TaskHandle_t xSDWriteTaskHandle;
extern TaskHandle_t xHRSensorTaskHandle;
extern TaskHandle_t xWiFiStreamTaskHandle;
extern TaskHandle_t xOLEDTaskHandle;
extern TaskHandle_t xButtonTaskHandle;
extern TaskHandle_t xBuzzerTaskHandle;

#endif // GLOBALS_H
