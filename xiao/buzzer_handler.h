#ifndef BUZZER_HANDLER_H
#define BUZZER_HANDLER_H

#include "globals.h"

void playTone(uint32_t frequency, uint32_t durationMs);
void sendBuzzerCmd(BuzzerCmd_t cmd);
void vBuzzerTask(void *pvParameters);

#endif // BUZZER_HANDLER_H
