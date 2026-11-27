#ifndef SENSOR_HANDLER_H
#define SENSOR_HANDLER_H

#include "globals.h"

bool burstReadIMU(int16_t &ax, int16_t &ay, int16_t &az,
                  int16_t &gx, int16_t &gy, int16_t &gz);

void vFastSensorTask(void *pvParameters);
void vHRSensorTask(void *pvParameters);

#endif // SENSOR_HANDLER_H
