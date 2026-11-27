// DAQ v15 — Ultra-Optimized 550Hz Binary Logger (Floor: 510Hz)
// SANKET - Stress Analysis using Neuro-Kinetic, Electromyographic and Tactile signals
// Architecture: Hardware-timer driven acquisition, lock-free pipeline, zero-contention I2C
//
// CORE 1: 550Hz IMU+ADC fast loop (hw timer) + SD batch writer
// CORE 0: 25Hz HR sensor + throttled OLED + WiFi stream + Button + Buzzer

#include <Arduino.h>
#include <Wire.h>

#include "config.h"
#include "globals.h"
#include "buzzer_handler.h"
#include "wifi_handler.h"
#include "sensor_handler.h"
#include "sd_handler.h"
#include "oled_handler.h"
#include "button_handler.h"

// ================= Hardware Timer ISR =================
// Fires every 1818μs (550Hz) — sends task notification to wake sensor task
void IRAM_ATTR onSampleTimer() {
  BaseType_t xHigherPriorityTaskWoken = pdFALSE;
  vTaskNotifyGiveFromISR(xFastSensorTaskHandle, &xHigherPriorityTaskWoken);
  portYIELD_FROM_ISR(xHigherPriorityTaskWoken);
}

// =====================================================
// SETUP
// =====================================================
void setup() {
  Serial.begin(115200);
  Wire.begin(SDA, SCL);
  Wire.setClock(400000);

  pinMode(BUTTON_PIN, INPUT_PULLUP);
  pinMode(GSR_PIN, INPUT);
  pinMode(EMG_PIN, INPUT);
  pinMode(BUZZER_PIN, OUTPUT);
  digitalWrite(BUZZER_PIN, LOW);

  // Priority inheritance mutex — prevents priority inversion on I2C bus
  xI2CMutex = xSemaphoreCreateMutex();
  xStateMutex = xSemaphoreCreateMutex();
  xBuzzerQueue = xQueueCreate(10, sizeof(BuzzerCmd_t));
  circBuffer_init(&circBuffer);

  // Initialize display
  u8x8.begin();
  u8x8.setFlipMode(0);
  u8x8.setFont(u8x8_font_amstrad_cpc_extended_r);
  u8x8.clear();

  // --- BOOT STEP 1: Display SANKET and full title for 3 seconds ---
  u8x8.drawString(0, 0, "===  SANKET  ===");
  u8x8.drawString(0, 2, "Stress Analysis ");
  u8x8.drawString(0, 3, "    using       ");
  u8x8.drawString(0, 4, "Neuro-Kinetic,  ");
  u8x8.drawString(0, 5, "EMG & Tactile   ");
  u8x8.drawString(0, 6, "    Signals     ");
  delay(3000);

  xTaskCreatePinnedToCore(vBuzzerTask, "Buzzer", 2048, NULL, 3,
                          &xBuzzerTaskHandle, 0);

  // --- BOOT STEP 2: Unified Initializing checklist screen ---
  u8x8.clear();
  u8x8.drawString(0, 0, "INITIALIZING...");

  // Check SD Card
  u8x8.drawString(0, 2, "SD Card:  Wait  ");
  delay(300);
  if (initSDCard()) {
    u8x8.drawString(0, 2, "SD Card:  OK    ");
    updateSDStats(); // Cache initial SD space & file counts
  } else {
    u8x8.drawString(0, 2, "SD Card:  FAIL  ");
    systemState = STATE_ERROR;
  }
  delay(300);

  // Check RTC
  u8x8.drawString(0, 3, "RTC:      Wait  ");
  delay(300);
  pcf.init();
  pcf.startClock();
  u8x8.drawString(0, 3, "RTC:      OK    ");
  delay(300);

  // Check IMU
  u8x8.drawString(0, 4, "IMU:      Wait  ");
  delay(300);
  icm20600.initialize();
  u8x8.drawString(0, 4, "IMU:      OK    ");
  delay(300);

  // Check MAX30105 (with critical halt fallback)
  u8x8.drawString(0, 5, "MAX30105: Wait  ");
  delay(300);
  if (particleSensor.begin(Wire, I2C_SPEED_FAST)) {
    // 400Hz sample rate, 4x averaging (100Hz ODR), Red+IR mode (2), 411us pulse
    // width, 4096 ADC range
    particleSensor.setup(0x1F, 4, 2, 400, 411, 4096);
    particleSensor.setPulseAmplitudeRed(0x0A);
    particleSensor.setPulseAmplitudeGreen(0);
    u8x8.drawString(0, 5, "MAX30105: OK    ");
    delay(1500); // Keep status checklist visible for a moment
  } else {
    u8x8.drawString(0, 5, "MAX30105: FAIL  ");
    Serial.println("MAX30105 Missing!");
    delay(1000);
    u8x8.clear();
    u8x8.drawString(0, 0, "MAX30105 CRITICAL");
    sendBuzzerCmd(BUZZER_ERROR_ALARM);
    while (1)
      ;
  }

  // --- BOOT STEP 3: Show AP creation stage ---
  u8x8.clear();
  u8x8.drawString(0, 0, "CREATING AP...  ");
  initWiFi();
  delay(500);

  // --- BOOT STEP 4: Show SSID, Password and IP for 3 seconds ---
  u8x8.clear();
  u8x8.drawString(0, 0, "WIFI AP ACTIVE  ");
  u8x8.setCursor(0, 2);
  u8x8.print("SSID:");
  u8x8.print("SANKET");
  u8x8.drawString(0, 4, "PW:Sanket4210   ");
  u8x8.drawString(0, 6, "IP:192.168.4.X");
  delay(3000);

  sendBuzzerCmd(BUZZER_BOOT_MELODY);

  // === CORE 1: Time-critical pipeline ===
  xTaskCreatePinnedToCore(vFastSensorTask, "FastSensor", 4096, NULL, 7,
                          &xFastSensorTaskHandle, 1);
  xTaskCreatePinnedToCore(vSDWriteTask, "SDWriter", 4096, NULL, 5,
                          &xSDWriteTaskHandle, 1);

  // === CORE 0: Background subsystems ===
  xTaskCreatePinnedToCore(vHRSensorTask, "HRSensor", 4096, NULL, 4,
                          &xHRSensorTaskHandle, 0);
  xTaskCreatePinnedToCore(vWiFiStreamTask, "WiFiStream", 4096, NULL, 3,
                          &xWiFiStreamTaskHandle, 0);
  xTaskCreatePinnedToCore(vButtonTask, "Button", 3072, NULL, 2,
                          &xButtonTaskHandle, 0);
  xTaskCreatePinnedToCore(vOLEDTask, "OLED", 4096, NULL, 1, &xOLEDTaskHandle,
                          0);

  // === Start hardware timer AFTER all tasks are created ===
  // Arduino Core v3.x API: timerBegin(freq_hz) returns timer handle
  sampleTimer = timerBegin(1000000); // 1MHz base frequency
  timerAttachInterrupt(sampleTimer, &onSampleTimer);
  timerAlarm(sampleTimer, SAMPLE_INTERVAL_US, true,
             0); // 1818μs, auto-reload, unlimited
}

void loop() { vTaskDelay(pdMS_TO_TICKS(1000)); }
