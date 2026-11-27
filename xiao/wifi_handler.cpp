#include "wifi_handler.h"

void initWiFi() {
  WiFi.mode(WIFI_AP);
  bool apCreated = WiFi.softAP(SSID, PASSWORD);
  if (apCreated) {
    wifiConnected = true;
    Serial.println("AP Created!");
    Serial.print("IP: ");
    Serial.println(WiFi.softAPIP());
  } else {
    wifiConnected = false;
    Serial.println("AP Failed.");
  }
}

void vWiFiStreamTask(void *pvParameters) {
  (void)pvParameters;
  SensorPacket_t pkt;

  for (;;) {
    if (systemState == STATE_RECORDING && wifiConnected) {
      uint32_t pending = circBuffer_count_udp(&circBuffer);

      if (pending > 0) {
        uint32_t localTail = circBuffer.udpTail;
        pkt = circBuffer.data[localTail];

        // Decimate: skip ahead to keep stream real-time
        if (pending > 200) {
          circBuffer.udpTail = circBuffer.head;
        } else {
          uint32_t skip = (pending > 11) ? 11 : pending;
          circBuffer.udpTail = (localTail + skip) & BUFFER_MASK;
        }

        udpClient.beginPacket(UDP_HOST, UDP_PORT);
        udpClient.write((uint8_t *)&pkt, sizeof(SensorPacket_t));
        udpClient.endPacket();
        totalPacketsStreamed++;
      }
    }
    vTaskDelay(pdMS_TO_TICKS(20));
  }
}
