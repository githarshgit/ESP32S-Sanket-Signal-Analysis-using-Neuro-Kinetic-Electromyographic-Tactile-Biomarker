#include "oled_handler.h"

// =====================================================
// Core 0: OLED Display Engine
// Throttled to 500ms during recording to minimize I2C contention.
// Handles Prompt and Converting pages cleanly.
// =====================================================
void vOLEDTask(void *pvParameters) {
  (void)pvParameters;

  for (;;) {
    // Determine refresh interval based on state
    uint32_t refreshMs = (systemState == STATE_RECORDING) ? 500 : 100;

    if (pageChanged) {
      if (xSemaphoreTake(xI2CMutex, pdMS_TO_TICKS(20)) == pdTRUE) {
        u8x8.clear();
        pageChanged = false;
        xSemaphoreGive(xI2CMutex);
      }
    }

    if (xSemaphoreTake(xI2CMutex, pdMS_TO_TICKS(15)) == pdTRUE) {

      if (systemState == STATE_CONVERT_PROMPT) {
        u8x8.drawString(0, 0, "CONVERT TO CSV? ");
        u8x8.drawString(0, 2, "                ");
        if (convertToCSVChoice) {
          u8x8.drawString(0, 3, " > YES          ");
          u8x8.drawString(0, 4, "   NO           ");
        } else {
          u8x8.drawString(0, 3, "   YES          ");
          u8x8.drawString(0, 4, " > NO           ");
        }
        u8x8.drawString(0, 6, "Short: Toggle   ");
        u8x8.drawString(0, 7, "Long: Select(2s)");
      } else if (systemState == STATE_CONVERTING) {
        u8x8.drawString(0, 0, "CONVERTING...   ");
        u8x8.drawString(0, 2, "Writing CSV file");
        u8x8.setCursor(0, 4);
        u8x8.print("Progress: ");
        u8x8.print(convertProgress);
        u8x8.print("%   ");
        u8x8.drawString(0, 6, "Please wait...  ");
        u8x8.drawString(0, 7, "                ");
      } else {
        switch (currentPage) {
        case 0:
          u8x8.drawString(0, 0, "SYSTEM UTILITY  ");
          {
            Time nowTime = pcf.getTime();
            u8x8.setCursor(0, 2);
            u8x8.print("Date: ");
            u8x8.print(nowTime.day);
            u8x8.print("/");
            u8x8.print(nowTime.month);
            u8x8.print("/20");
            u8x8.print(nowTime.year);
            u8x8.setCursor(0, 3);
            u8x8.print("Time: ");
            u8x8.print(nowTime.hour);
            u8x8.print(":");
            if (nowTime.minute < 10)
              u8x8.print("0");
            u8x8.print(nowTime.minute);
            u8x8.print(":");
            if (nowTime.second < 10)
              u8x8.print("0");
            u8x8.print(nowTime.second);
          }
          u8x8.setCursor(0, 5);
          u8x8.print("RAM: ");
          u8x8.print(ESP.getFreeHeap() / 1024);
          u8x8.print(" KB   ");
          u8x8.setCursor(0, 6);
          u8x8.print("SD: ");
          u8x8.print(sdFreeSpaceMB);
          u8x8.print("MB");
          u8x8.setCursor(0, 7);
          u8x8.print("bins:(");
          u8x8.print(sdBinFileCount);
          u8x8.print(")");
          u8x8.drawString(13, 7, ("1/7"));
          break;

        case 1:
          u8x8.drawString(0, 0, "NETWORK & STREAM");
          u8x8.setCursor(0, 2);
          u8x8.print("SSID: ");
          u8x8.print("SANKET");
          u8x8.setCursor(0, 4);
          u8x8.print("PW: Sanket4210  ");
          u8x8.setCursor(0, 6);
          u8x8.print("IP: 192.168.4.X ");
          u8x8.setCursor(0, 7);
          u8x8.print("TX:");
          u8x8.print(totalPacketsStreamed);
          u8x8.drawString(13, 7, "2/7");
          break;

        case 2:
          u8x8.drawString(0, 0, "STORAGE INFO  ");
          u8x8.setCursor(0, 2);
          u8x8.print("Status:");
          if (systemState == STATE_IDLE)
            u8x8.print("IDLE     ");
          else if (systemState == STATE_RECORDING)
            u8x8.print("RECORDING");
          else if (systemState == STATE_ERROR)
            u8x8.print("FAULT!   ");

          u8x8.setCursor(0, 4);
          u8x8.print("Log:");
          u8x8.print(totalPacketsLogged);

          // Show elapsed recording time in seconds
          if (systemState == STATE_RECORDING) {
            uint32_t elapsedSec = (millis() - recordingStartMs) / 1000;
            u8x8.setCursor(0, 6);
            u8x8.print("Time: ");
            u8x8.print(elapsedSec);
            u8x8.print(" s");
          } else {
            u8x8.setCursor(0, 6);
            u8x8.print("Time: -- s      ");
          }
          // Show real-time Hz during recording
          u8x8.setCursor(0, 7);
          u8x8.print("Hz: ");
          u8x8.print((int)actualHz);

          u8x8.drawString(13, 7, "3/7");
          break;

        case 3:
          u8x8.drawString(5, 0, "ACCEL           ");
          u8x8.setCursor(4, 2);
          u8x8.print("X: ");
          u8x8.print(accX);
          u8x8.print("      ");
          u8x8.setCursor(4, 4);
          u8x8.print("Y: ");
          u8x8.print(accY);
          u8x8.print("      ");
          u8x8.setCursor(4, 6);
          u8x8.print("Z: ");
          u8x8.print(accZ);
          u8x8.print("      ");
          u8x8.drawString(0, 7, "             4/7");
          break;

        case 4:
          u8x8.drawString(5, 0, "GYRO            ");
          u8x8.setCursor(4, 2);
          u8x8.print("X: ");
          u8x8.print(gyroX);
          u8x8.print("      ");
          u8x8.setCursor(4, 4);
          u8x8.print("Y: ");
          u8x8.print(gyroY);
          u8x8.print("      ");
          u8x8.setCursor(4, 6);
          u8x8.print("Z: ");
          u8x8.print(gyroZ);
          u8x8.print("      ");
          u8x8.drawString(0, 7, "             5/7");
          break;

        case 5:
          u8x8.drawString(2, 0, "HEART RATE      ");
          u8x8.setCursor(4, 2);
          u8x8.print("AVG: ");
          u8x8.print(beatAvg);
          u8x8.print("      ");
          u8x8.setCursor(4, 4);
          u8x8.print("BPM: ");
          u8x8.print((int)beatsPerMinute);
          u8x8.print("      ");
          u8x8.setCursor(3, 6);
          u8x8.print(irValue > 50000 ? "Finger:OK   " : "Finger:None");
          u8x8.drawString(0, 7, "             6/7");
          break;

        case 6:
          u8x8.drawString(2, 0, "BIOMETRICS      ");
          u8x8.setCursor(2, 3);
          u8x8.print("GSR: ");
          u8x8.print(gsrRaw);
          u8x8.print("      ");
          u8x8.setCursor(2, 5);
          u8x8.print("EMG: ");
          u8x8.print(emgRaw);
          u8x8.print("      ");
          u8x8.drawString(0, 7, "             7/7");
          break;
        }
      }
      xSemaphoreGive(xI2CMutex);
    }
    vTaskDelay(pdMS_TO_TICKS(refreshMs));
  }
}
