#ifndef CONFIG_H
#define CONFIG_H

#include <Arduino.h>

// ================= Network Credentials (AP Mode) =================
extern const char *SSID;
extern const char *PASSWORD;
extern const char *UDP_HOST;
extern const uint16_t UDP_PORT;

// ================= Pins =================
extern const uint8_t BUTTON_PIN;
extern const uint8_t SD_CS_PIN;
extern const uint8_t GSR_PIN;
extern const uint8_t EMG_PIN;
extern const uint8_t BUZZER_PIN;

// ================= Timing =================
// 550Hz = 1818μs per sample (floor: 510Hz = 1961μs)
extern const uint32_t SAMPLE_INTERVAL_US;

// ================= Lock-Free Ring Buffer =================
#define BUFFER_SIZE 4096
#define BUFFER_MASK (BUFFER_SIZE - 1)

// 32 packets per SD write batch (1280 bytes)
#define BATCH_WRITE_SIZE 32

// Pre-allocate 40MB contiguous (~6 minutes at 550Hz * 40 bytes = 22KB/s)
#define LOG_FILE_SIZE (40UL * 1024UL * 1024UL)

// ================= ICM20600 Burst Read =================
#define ICM20600_I2C_ADDR 0x69
#define ICM20600_ACCEL_XOUT 0x3B // 14 bytes: Acc(6) + Temp(2) + Gyro(6)

// ================= Structures & Enums =================
typedef enum {
  STATE_IDLE,
  STATE_RECORDING,
  STATE_ERROR,
  STATE_CONVERT_PROMPT,
  STATE_CONVERTING
} SystemState_t;

typedef enum {
  BUZZER_BOOT_MELODY,
  BUZZER_SHORT_CLICK,
  BUZZER_LONG_PRESS,
  BUZZER_ERROR_ALARM
} BuzzerCmd_t;

// 40 bytes packed
typedef struct __attribute__((packed)) {
  uint64_t timestamp_ms;
  float seconds;
  int16_t accX, accY, accZ;
  int16_t gyroX, gyroY, gyroZ;
  float bpm;
  int beatAvg;
  int gsr;
  int emg;
} SensorPacket_t;

// Lock-free SPMC ring buffer
typedef struct {
  SensorPacket_t data[BUFFER_SIZE];
  volatile uint32_t head;    // Written ONLY by fast sensor task
  volatile uint32_t sdTail;  // Written ONLY by SD writer task
  volatile uint32_t udpTail; // Written ONLY by WiFi stream task
} CircularBuffer_t;

// Inline circular buffer helpers
static inline void circBuffer_init(CircularBuffer_t *buf) {
  buf->head = 0;
  buf->sdTail = 0;
  buf->udpTail = 0;
}

static inline bool circBuffer_push(CircularBuffer_t *buf, const SensorPacket_t *packet) {
  uint32_t nextHead = (buf->head + 1) & BUFFER_MASK;
  if (nextHead == buf->sdTail)
    return false; // Full

  buf->data[buf->head] = *packet;
  __asm__ __volatile__("" ::: "memory"); // Compiler barrier
  buf->head = nextHead;
  return true;
}

static inline uint32_t circBuffer_count_sd(CircularBuffer_t *buf) {
  return (buf->head - buf->sdTail) & BUFFER_MASK;
}

static inline uint32_t circBuffer_count_udp(CircularBuffer_t *buf) {
  return (buf->head - buf->udpTail) & BUFFER_MASK;
}

#endif // CONFIG_H
