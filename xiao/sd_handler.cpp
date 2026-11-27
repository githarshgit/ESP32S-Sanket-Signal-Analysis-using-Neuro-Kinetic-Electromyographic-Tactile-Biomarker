#include "sd_handler.h"

// =====================================================
// SD Card Init — 50MHz SPI for max throughput
// =====================================================
bool initSDCard() {
  if (!sd.begin(SD_CS_PIN, SD_SCK_MHZ(50))) {
    return false;
  }
  sdInitialized = true;
  return true;
}

// =====================================================
// Calculate SD Free Space (MB) and total count of .bin files
// (Runs on Core 0 context to keep Fast Sensor Loop timing 100% clean)
// =====================================================
void updateSDStats() {
  if (sdInitialized) {
    // 1. Calculate free space (sectors per cluster / 2048 converts blocks to MB)
    uint32_t freeClusters = sd.freeClusterCount();
    uint32_t sectorsPerCluster = sd.vol()->sectorsPerCluster();
    sdFreeSpaceMB = (freeClusters * sectorsPerCluster) / 2048;

    // 2. Count total .bin files in root directory
    FsFile root;
    uint32_t count = 0;
    if (root.open("/")) {
      FsFile file;
      while (file.openNext(&root, O_RDONLY)) {
        if (!file.isDir()) {
          char name[64];
          if (file.getName(name, sizeof(name))) {
            size_t len = strlen(name);
            if (len > 4 && strcasecmp(name + len - 4, ".bin") == 0) {
              count++;
            }
          }
        }
        file.close();
      }
      root.close();
    }
    sdBinFileCount = count;
  }
}

// =====================================================
// Core 1: Low-Latency SD Batch Writer
// =====================================================
void vSDWriteTask(void *pvParameters) {
  (void)pvParameters;
  static SensorPacket_t writeBlock[BATCH_WRITE_SIZE];
  uint32_t lastSyncMs = millis();

  for (;;) {
    if (systemState == STATE_RECORDING && sdInitialized) {
      // Drain buffer in bursts — process all available batches
      while (circBuffer_count_sd(&circBuffer) >= BATCH_WRITE_SIZE) {
        uint32_t localTail = circBuffer.sdTail;
        for (uint32_t i = 0; i < BATCH_WRITE_SIZE; i++) {
          writeBlock[i] = circBuffer.data[localTail];
          localTail = (localTail + 1) & BUFFER_MASK;
        }
        // Commit tail atomically
        circBuffer.sdTail = localTail;

        size_t written =
            binFile.write((const uint8_t *)writeBlock,
                          sizeof(SensorPacket_t) * BATCH_WRITE_SIZE);
        if (written > 0) {
          totalPacketsLogged += BATCH_WRITE_SIZE;
        } else {
          Serial.println("SD Write Fault!");
          break;
        }
      }

      // Sync FAT tables every 5 seconds
      if (millis() - lastSyncMs >= 5000) {
        binFile.sync();
        lastSyncMs = millis();
      }
    }
    vTaskDelay(pdMS_TO_TICKS(2));
  }
}

// =====================================================
// On-Device Binary to CSV Converter
// =====================================================
bool performBinaryToCSVConversion(const char *binPath, const char *csvPath) {
  FsFile sourceFile;
  FsFile destFile;

  // Open files safely
  if (!sourceFile.open(binPath, O_RDONLY)) {
    Serial.println("Convert: Failed to open source bin file");
    return false;
  }

  if (!destFile.open(csvPath, O_WRONLY | O_CREAT | O_TRUNC)) {
    Serial.println("Convert: Failed to open dest csv file");
    sourceFile.close();
    return false;
  }

  // Write CSV Header row
  const char *header = "timestamp_ms,seconds,accX,accY,accZ,gyroX,gyroY,gyroZ,"
                       "bpm,beatAvg,gsr,emg\n";
  destFile.write(header);

  uint32_t totalBytes = sourceFile.fileSize();
  uint32_t bytesRead = 0;
  SensorPacket_t packet;
  uint32_t packetCount = 0;

  // Reset progress tracker
  convertProgress = 0;

  while (sourceFile.read(&packet, sizeof(SensorPacket_t)) ==
         sizeof(SensorPacket_t)) {
    bytesRead += sizeof(SensorPacket_t);
    packetCount++;

    // Format row string matching standard CSV format
    char row[160];
    int rowLen = snprintf(
        row, sizeof(row), "%llu,%.3f,%d,%d,%d,%d,%d,%d,%.1f,%d,%d,%d\n",
        (unsigned long long)packet.timestamp_ms, packet.seconds, packet.accX,
        packet.accY, packet.accZ, packet.gyroX, packet.gyroY, packet.gyroZ,
        packet.bpm, packet.beatAvg, packet.gsr, packet.emg);

    destFile.write(row, rowLen);

    // Update progress percentage
    if (totalBytes > 0) {
      convertProgress = (bytesRead * 100) / totalBytes;
    }

    // Yield control to let other processes run every 100 packets
    if (packetCount % 100 == 0) {
      vTaskDelay(pdMS_TO_TICKS(5));
    }
  }

  sourceFile.close();
  destFile.close();
  return true;
}
