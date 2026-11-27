#include "globals.h"

// ================= Global Drivers =================
U8X8_SSD1306_128X64_NONAME_HW_I2C u8x8(U8X8_PIN_NONE, SCL, SDA);
ICM20600 icm20600(true);
MAX30105 particleSensor;
PCF8563 pcf;
WiFiUDP udpClient;

SdFat sd;
FsFile binFile;

// ================= Hardware Timer =================
hw_timer_t *sampleTimer = NULL;

// ================= Shared State =================
volatile SystemState_t systemState = STATE_IDLE;
volatile bool sdInitialized = false;
volatile bool wifiConnected = false;
volatile uint32_t totalPacketsLogged = 0;
volatile uint32_t totalPacketsStreamed = 0;
volatile uint64_t recordingStartMs = 0;

volatile bool convertToCSVChoice = true;
volatile int convertProgress = 0;
char finalBinFilename[128] = {0};

// SD stats variables
volatile uint32_t sdFreeSpaceMB = 0;
volatile uint32_t sdBinFileCount = 0;

// Cached IMU values
volatile int16_t accX = 0, accY = 0, accZ = 0;
volatile int16_t gyroX = 0, gyroY = 0, gyroZ = 0;

// HR values
volatile float beatsPerMinute = 0;
volatile int beatAvg = 0;
volatile long irValue = 0;

// ADC values
volatile int gsrRaw = 0;
volatile int emgRaw = 0;

// UI state
volatile uint8_t currentPage = 0;
volatile bool pageChanged = true;

// Diagnostics
volatile uint32_t actualSampleCount = 0;
volatile float actualHz = 0;

// ================= FreeRTOS Sync =================
xSemaphoreHandle xI2CMutex = NULL;
xSemaphoreHandle xStateMutex = NULL;
QueueHandle_t xBuzzerQueue = NULL;
CircularBuffer_t circBuffer;

// ================= Task Handles =================
TaskHandle_t xFastSensorTaskHandle = NULL;
TaskHandle_t xSDWriteTaskHandle = NULL;
TaskHandle_t xHRSensorTaskHandle = NULL;
TaskHandle_t xWiFiStreamTaskHandle = NULL;
TaskHandle_t xOLEDTaskHandle = NULL;
TaskHandle_t xButtonTaskHandle = NULL;
TaskHandle_t xBuzzerTaskHandle = NULL;
