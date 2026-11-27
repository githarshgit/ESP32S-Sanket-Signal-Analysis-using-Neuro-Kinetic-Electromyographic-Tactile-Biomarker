#include "button_handler.h"
#include "buzzer_handler.h"
#include "sd_handler.h"

// =====================================================
// Core 0: Button Handler & File Pre-allocation
// =====================================================
void vButtonTask(void *pvParameters) {
  (void)pvParameters;
  bool lastState = HIGH;
  uint32_t pressStartMs = 0;
  bool isPressing = false;

  // Static strings to store active and start timestamps across runs
  static char activeFilename[64] = {0};
  static char startTimestampStr[32] = {0};

  for (;;) {
    bool currentState = digitalRead(BUTTON_PIN);

    if (lastState == HIGH && currentState == LOW) {
      pressStartMs = millis();
      isPressing = true;
    } else if (lastState == LOW && currentState == HIGH) {
      if (isPressing) {
        uint32_t holdTime = millis() - pressStartMs;
        isPressing = false;
        // Short button press (threshold 2s now)
        if (holdTime >= 50 && holdTime < 2000) {
          if (systemState == STATE_CONVERT_PROMPT) {
            convertToCSVChoice = !convertToCSVChoice;
            pageChanged = true;
            sendBuzzerCmd(BUZZER_SHORT_CLICK);
          } else {
            currentPage =
                (currentPage + 1) %
                7; // Loop through 7 pages total (since Mag is removed)
            pageChanged = true;
            sendBuzzerCmd(BUZZER_SHORT_CLICK);
          }
        }
      }
    }

    // Long press detection (2 seconds)
    if (isPressing && (millis() - pressStartMs >= 2000)) {
      isPressing = false;

      xSemaphoreTake(xStateMutex, portMAX_DELAY);
      if (systemState == STATE_IDLE) {
        if (!sdInitialized)
          sdInitialized = initSDCard();

        if (sdInitialized) {
          // Read current RTC time with mutex protection
          Time startTime;
          bool gotTime = false;
          if (xSemaphoreTake(xI2CMutex, pdMS_TO_TICKS(100)) == pdTRUE) {
            startTime = pcf.getTime();
            gotTime = true;
            xSemaphoreGive(xI2CMutex);
          }

          // Generate dynamic file name YYYYMMDD_HHMMSS.bin
          if (gotTime) {
            snprintf(startTimestampStr, sizeof(startTimestampStr),
                     "%04d%02d%02d_%02d%02d%02d", 2000 + startTime.year,
                     startTime.month, startTime.day, startTime.hour,
                     startTime.minute, startTime.second);
          } else {
            // Fallback unique start string if RTC read failed
            snprintf(startTimestampStr, sizeof(startTimestampStr), "rec_%lu",
                     millis());
          }

          snprintf(activeFilename, sizeof(activeFilename), "/%s.bin",
                   startTimestampStr);
          Serial.printf("Opening file for logging: %s\n", activeFilename);

          if (binFile.open(activeFilename, O_RDWR | O_CREAT | O_AT_END)) {
            if (binFile.preAllocate(LOG_FILE_SIZE)) {
              Serial.println("Pre-allocated 40MB contiguous.");
              recordingStartMs = millis();
              actualSampleCount = 0;
              totalPacketsLogged = 0;
              systemState = STATE_RECORDING;
              sendBuzzerCmd(BUZZER_LONG_PRESS);
            } else {
              Serial.println("Pre-allocation Failed!");
              binFile.close();
              systemState = STATE_ERROR;
              sendBuzzerCmd(BUZZER_ERROR_ALARM);
            }
          } else {
            Serial.println("Failed to open file!");
            systemState = STATE_ERROR;
            sendBuzzerCmd(BUZZER_ERROR_ALARM);
          }
        } else {
          systemState = STATE_ERROR;
          sendBuzzerCmd(BUZZER_ERROR_ALARM);
        }
      } else if (systemState == STATE_RECORDING) {
        // Stop recording state first (prevents fast sensor task from pushing
        // new packets)
        systemState = STATE_CONVERT_PROMPT;
        pageChanged = true;

        // Wait briefly for SDWriter task to write any active batch
        vTaskDelay(pdMS_TO_TICKS(50));

        // Flush any remaining packets from the ring buffer (less than a full
        // 32-packet batch)
        uint32_t remaining = circBuffer_count_sd(&circBuffer);
        if (remaining > 0 && sdInitialized) {
          static SensorPacket_t flushBlock[BATCH_WRITE_SIZE];
          uint32_t localTail = circBuffer.sdTail;
          for (uint32_t i = 0; i < remaining; i++) {
            flushBlock[i] = circBuffer.data[localTail];
            localTail = (localTail + 1) & BUFFER_MASK;
          }
          circBuffer.sdTail = localTail;

          size_t written = binFile.write((const uint8_t *)flushBlock,
                                         sizeof(SensorPacket_t) * remaining);
          if (written > 0) {
            totalPacketsLogged += remaining;
          }
        }

        // Get ending RTC time with mutex protection
        Time endTime;
        bool gotEndTime = false;
        if (xSemaphoreTake(xI2CMutex, pdMS_TO_TICKS(100)) == pdTRUE) {
          endTime = pcf.getTime();
          gotEndTime = true;
          xSemaphoreGive(xI2CMutex);
        }

        // Truncate the file to release pre-allocated space that wasn't used
        binFile.truncate();
        binFile.close();

        // Rename the file to include starting-ending datetime:
        // YYYYMMDD_HHMMSS-YYYYMMDD_HHMMSS.bin
        if (gotEndTime) {
          snprintf(finalBinFilename, sizeof(finalBinFilename),
                   "/%s-%04d%02d%02d_%02d%02d%02d.bin", startTimestampStr,
                   2000 + endTime.year, endTime.month, endTime.day,
                   endTime.hour, endTime.minute, endTime.second);

          Serial.printf("Renaming %s to %s\n", activeFilename,
                        finalBinFilename);
          if (sd.rename(activeFilename, finalBinFilename)) {
            Serial.println("Rename successful.");
          } else {
            Serial.println("Rename failed!");
            // Keep activeFilename as fallback
            strncpy(finalBinFilename, activeFilename, sizeof(finalBinFilename));
          }
        } else {
          // If RTC fails on stop, keep starting name
          strncpy(finalBinFilename, activeFilename, sizeof(finalBinFilename));
          Serial.println("RTC read failed on stop, file renaming skipped.");
        }

        Serial.printf("Stopped. %lu packets logged.\n", totalPacketsLogged);
        sendBuzzerCmd(BUZZER_LONG_PRESS);
      } else if (systemState == STATE_CONVERT_PROMPT) {
        if (convertToCSVChoice) {
          // USER CHOSE YES -> Convert to CSV
          systemState = STATE_CONVERTING;
          pageChanged = true;
          sendBuzzerCmd(BUZZER_SHORT_CLICK);

          // Build CSV filename by changing extension
          char csvFilename[128];
          strncpy(csvFilename, finalBinFilename, sizeof(csvFilename));
          size_t len = strlen(csvFilename);
          if (len > 4 && strcmp(csvFilename + len - 4, ".bin") == 0) {
            strcpy(csvFilename + len - 4, ".csv");
          } else {
            strcat(csvFilename, ".csv");
          }

          Serial.printf("Converting %s to %s...\n", finalBinFilename,
                        csvFilename);

          // Run conversion in this low-priority task context
          bool success =
              performBinaryToCSVConversion(finalBinFilename, csvFilename);
          if (success) {
            Serial.println("Conversion complete!");
            sendBuzzerCmd(BUZZER_BOOT_MELODY);
          } else {
            Serial.println("Conversion failed!");
            sendBuzzerCmd(BUZZER_ERROR_ALARM);
          }
        } else {
          // USER CHOSE NO -> Skip conversion
          sendBuzzerCmd(BUZZER_SHORT_CLICK);
        }

        // Return to Normal IDLE state
        systemState = STATE_IDLE;
        pageChanged = true;
        updateSDStats(); // Update SD card free space and file count stats
      }
      xSemaphoreGive(xStateMutex);
    }

    lastState = currentState;
    vTaskDelay(pdMS_TO_TICKS(15));
  }
}
