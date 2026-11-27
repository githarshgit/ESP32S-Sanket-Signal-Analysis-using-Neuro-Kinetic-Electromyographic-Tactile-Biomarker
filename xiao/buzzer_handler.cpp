#include "buzzer_handler.h"

void sendBuzzerCmd(BuzzerCmd_t cmd) {
  if (xBuzzerQueue != NULL)
    xQueueSend(xBuzzerQueue, &cmd, 0);
}

void playTone(uint32_t frequency, uint32_t durationMs) {
  if (frequency == 0) {
    vTaskDelay(pdMS_TO_TICKS(durationMs));
    return;
  }
  uint32_t periodUs = 1000000 / frequency;
  uint32_t halfPeriodUs = periodUs / 2;
  uint32_t iterations = (durationMs * 1000) / periodUs;
  for (uint32_t i = 0; i < iterations; i++) {
    digitalWrite(BUZZER_PIN, HIGH);
    delayMicroseconds(halfPeriodUs);
    digitalWrite(BUZZER_PIN, LOW);
    delayMicroseconds(halfPeriodUs);
  }
}

void vBuzzerTask(void *pvParameters) {
  (void)pvParameters;
  BuzzerCmd_t cmd;
  for (;;) {
    if (xQueueReceive(xBuzzerQueue, &cmd, portMAX_DELAY) == pdTRUE) {
      switch (cmd) {
      case BUZZER_BOOT_MELODY:
        playTone(2000, 60);
        vTaskDelay(pdMS_TO_TICKS(30));
        playTone(2400, 60);
        vTaskDelay(pdMS_TO_TICKS(30));
        playTone(2900, 120);
        break;
      case BUZZER_SHORT_CLICK:
        playTone(2700, 20);
        break;
      case BUZZER_LONG_PRESS:
        playTone(1800, 400);
        break;
      case BUZZER_ERROR_ALARM:
        for (int i = 0; i < 5; i++) {
          playTone(1000, 100);
          vTaskDelay(pdMS_TO_TICKS(60));
        }
        break;
      }
    }
  }
}
