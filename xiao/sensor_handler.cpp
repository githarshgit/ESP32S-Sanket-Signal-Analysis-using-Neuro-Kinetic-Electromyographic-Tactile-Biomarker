#include "sensor_handler.h"

// ================= 14-Byte I2C Burst Read =================
// Reads AccXYZ + GyroXYZ in ONE I2C transaction (~0.35ms at 400kHz)
// Returns false if I2C communication fails
bool burstReadIMU(int16_t &ax, int16_t &ay, int16_t &az,
                  int16_t &gx, int16_t &gy, int16_t &gz) {
  Wire.beginTransmission(ICM20600_I2C_ADDR);
  Wire.write(ICM20600_ACCEL_XOUT);
  if (Wire.endTransmission(false) != 0)
    return false;

  uint8_t received = Wire.requestFrom((uint8_t)ICM20600_I2C_ADDR, (uint8_t)14);
  if (received < 14)
    return false;

  uint8_t buf[14];
  for (uint8_t i = 0; i < 14; i++) {
    buf[i] = Wire.read();
  }

  // Bytes 0-5: AccX(H,L), AccY(H,L), AccZ(H,L)
  ax = (int16_t)((buf[0] << 8) | buf[1]);
  ay = (int16_t)((buf[2] << 8) | buf[3]);
  az = (int16_t)((buf[4] << 8) | buf[5]);
  // Bytes 6-7: Temperature (skip)
  // Bytes 8-13: GyroX(H,L), GyroY(H,L), GyroZ(H,L)
  gx = (int16_t)((buf[8] << 8) | buf[9]);
  gy = (int16_t)((buf[10] << 8) | buf[11]);
  gz = (int16_t)((buf[12] << 8) | buf[13]);
  return true;
}

// =====================================================
// Core 1: 550Hz Fast Sensor Acquisition (HW Timer Driven)
// =====================================================
void vFastSensorTask(void *pvParameters) {
  (void)pvParameters;

  // Cached IMU values for when I2C bus is busy
  int16_t cachedAx = 0, cachedAy = 0, cachedAz = 0;
  int16_t cachedGx = 0, cachedGy = 0, cachedGz = 0;

  // Hz tracking
  uint32_t hzCounter = 0;
  uint32_t hzLastMs = millis();

  for (;;) {
    // Block until hardware timer fires (1818μs precision)
    ulTaskNotifyTake(pdTRUE, portMAX_DELAY);

    // --- 1. ADC reads — no I2C, no mutex, ~40μs total ---
    int localGsr = analogRead(GSR_PIN);
    int localEmg = analogRead(EMG_PIN);
    gsrRaw = localGsr;
    emgRaw = localEmg;

    // --- 2. IMU burst read — non-blocking I2C mutex ---
    int16_t ax, ay, az, gx, gy, gz;

    if (xSemaphoreTake(xI2CMutex, 0) == pdTRUE) {
      // Got the bus — do fresh burst read
      if (burstReadIMU(ax, ay, az, gx, gy, gz)) {
        cachedAx = ax;
        cachedAy = ay;
        cachedAz = az;
        cachedGx = gx;
        cachedGy = gy;
        cachedGz = gz;
      } else {
        // I2C error — use cached
        ax = cachedAx;
        ay = cachedAy;
        az = cachedAz;
        gx = cachedGx;
        gy = cachedGy;
        gz = cachedGz;
      }
      xSemaphoreGive(xI2CMutex);
    } else {
      // Bus busy (OLED or HR using it) — use cached values
      ax = cachedAx;
      ay = cachedAy;
      az = cachedAz;
      gx = cachedGx;
      gy = cachedGy;
      gz = cachedGz;
    }

    // Update shared display values
    accX = ax;
    accY = ay;
    accZ = az;
    gyroX = gx;
    gyroY = gy;
    gyroZ = gz;

    // --- 3. Push to ring buffer if recording ---
    if (systemState == STATE_RECORDING) {
      uint64_t ms = millis();
      uint64_t elapsedMs =
          (ms >= recordingStartMs) ? (ms - recordingStartMs) : 0;

      SensorPacket_t packet;
      packet.timestamp_ms = ms;
      packet.seconds = (float)elapsedMs / 1000.0f;
      packet.accX = ax;
      packet.accY = ay;
      packet.accZ = az;
      packet.gyroX = gx;
      packet.gyroY = gy;
      packet.gyroZ = gz;
      packet.bpm = beatsPerMinute;
      packet.beatAvg = beatAvg;
      packet.gsr = localGsr;
      packet.emg = localEmg;

      circBuffer_push(&circBuffer, &packet);
    }

    // --- 4. Hz tracking (update every second) ---
    hzCounter++;
    uint32_t nowMs = millis();
    if (nowMs - hzLastMs >= 1000) {
      actualHz = (float)hzCounter * 1000.0f / (float)(nowMs - hzLastMs);
      actualSampleCount += hzCounter;
      hzCounter = 0;
      hzLastMs = nowMs;
    }
  }
}

// =====================================================
// Core 0: Heart Rate Sensor (50Hz Polling, 100Hz ODR FIFO Processing)
// =====================================================
void vHRSensorTask(void *pvParameters) {
  (void)pvParameters;
  const byte RATE_SIZE = 4;
  byte rates[RATE_SIZE] = {0};
  byte rateSpot = 0;
  long lastBeat = 0;

  for (;;) {
    if (xSemaphoreTake(xI2CMutex, pdMS_TO_TICKS(10)) == pdTRUE) {
      // Fetch accumulated samples from the sensor hardware FIFO
      particleSensor.check();

      // Process all available samples sequentially
      while (particleSensor.available()) {
        long localIR = particleSensor.getFIFOIR();
        irValue = localIR; // Update shared global value for OLED/packets

        if (localIR < 50000) {
          // Reset rate tracking if finger is not present on the sensor
          beatsPerMinute = 0;
          beatAvg = 0;
          rateSpot = 0;
          memset(rates, 0, sizeof(rates));
        } else {
          // Pass sample to the beat detection algorithm
          if (checkForBeat(localIR)) {
            long delta = millis() - lastBeat;
            lastBeat = millis();
            beatsPerMinute = 60.0 / (delta / 1000.0);

            if (beatsPerMinute > 20 && beatsPerMinute < 255) {
              rates[rateSpot++] = (byte)beatsPerMinute;
              rateSpot %= RATE_SIZE;

              int tempAvg = 0;
              for (byte i = 0; i < RATE_SIZE; i++) {
                tempAvg += rates[i];
              }
              beatAvg = tempAvg / RATE_SIZE;
            }
          }
        }

        // Move to the next sample in the library's buffer
        particleSensor.nextSample();
      }
      xSemaphoreGive(xI2CMutex);
    }
    vTaskDelay(pdMS_TO_TICKS(
        20)); // Poll at 50Hz (every 20ms) to easily keep up with 100Hz ODR
  }
}
