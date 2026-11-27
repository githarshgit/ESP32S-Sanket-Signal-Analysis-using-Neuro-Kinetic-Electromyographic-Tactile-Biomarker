#ifndef SD_HANDLER_H
#define SD_HANDLER_H

#include "globals.h"

bool initSDCard();
void updateSDStats();
bool performBinaryToCSVConversion(const char *binPath, const char *csvPath);
void vSDWriteTask(void *pvParameters);

#endif // SD_HANDLER_H
