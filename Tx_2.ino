#define MAX_FRAME_SIZE 40000  // adjust depending on resolution
#include <RS-FEC.h>
HardwareSerial SerialLifi(2);  // Use UART2 instance

gpio_num_t txPin[4] = {
  GPIO_NUM_25,
  GPIO_NUM_27,
  GPIO_NUM_33,
  GPIO_NUM_32  
};

uint8_t frameBuffer[MAX_FRAME_SIZE];
const int blockSize = 100;
uint8_t frameLen[4];
volatile int byteIndex = 0;

volatile int lenSize = 4;
static bool half = false;
static bool checkLen = 0;
bool txTimerRunning = false;

const unsigned long PULSE = 500;   // '0' pulse (µs)
hw_timer_t * timerTx = NULL;

// =================================================
// 🚀🚀 NEW VARIABLES FOR DOUBLE BUFFERING
uint8_t dataBuffer1[102];


volatile int cnt3 = 0;
volatile int cnt4 = 0;
volatile bool timerFlag = false;
// =================================================

volatile bool chk_buf = true; 
bool chk_buf2 = true;
volatile long chkSent = 0;
volatile long trackLength = 0;
volatile int sendLen = 100;

// =================================================
// Send Bytes
void IRAM_ATTR sendData() {
  //==================================================
  uint8_t value = dataBuffer1[byteIndex];
  uint8_t nibble = half ? (value & 0x0F) : (value >> 4);
  half = !half;
  if (!half) {
    byteIndex++;
  }
  gpio_set_level(txPin[0], nibble & (1 << 3));
  gpio_set_level(txPin[1], nibble & (1 << 2));
  gpio_set_level(txPin[2], nibble & (1 << 1));
  gpio_set_level(txPin[3], nibble & (1 << 0));

  cnt3++;
  if (cnt3 == 20 && byteIndex<81){
    cnt3 = 0;
    timerRestart(timerTx);
  }

  if (byteIndex == (blockSize + 2)) {
    //Serial.print("BI="); Serial.println(byteIndex);
    gpio_set_level(txPin[0], 0);
    gpio_set_level(txPin[1], 0);
    gpio_set_level(txPin[2], 0);
    gpio_set_level(txPin[3], 0);

    byteIndex = 0;
    cnt3 = 0;
    timerStop(timerTx);
    timerFlag = false;
    // delayMicroseconds(200);
    // timerStart(timerTx);

  }
}

  
// ==============================================================
void setup() {
  Serial.begin(115200);

  for (int i = 0; i < 4; i++) {
    gpio_set_direction(txPin[i], GPIO_MODE_OUTPUT);
  }

  // Data Timer
  timerTx = timerBegin(1000000);
  // Attach ISR
  timerAttachInterrupt(timerTx, &sendData);
  timerAlarm(timerTx, PULSE, true, 0);  // frequency in Hz, repeat=true
  timerStop(timerTx);

  Serial.println("Transmitter is Ready...");
}

long totalSize = 0;
// ============================================
// Main Data Loop
 void loop() {
  int received = 0;
  checkLen = false;

  // ✅ NEW: Check for the start signal
  if (Serial.available()) {
    if (Serial.find("START")) {
      // ✅ NEW: Read the file size sent by Python (4 bytes as long)
      while (Serial.available() < 4);
      totalSize = 0;
      for (int i = 0; i < 4; i++) {
        totalSize |= (long)Serial.read() << (8 * i);
      }

      Serial.println("START OK");
      checkLen = true;
    }
  }



  // ============================================
  // ✅ Main Data Loop
  while (checkLen) {
    //✅ NEW: Send ACK so Python sends next 100 bytes
    Serial.write("OK", 2);

    uint8_t encoded[100];
    int n = Serial.readBytes((char*)encoded, 100);

    // Wait for the timer to be ready
    while (timerFlag) {}

    sendLen = blockSize;
    memset(dataBuffer1, 0, sizeof(dataBuffer1));

    // ✅ Copy marker + 100-byte chunk
    dataBuffer1[0] = 255;
    memcpy(dataBuffer1 + 1, encoded, n);


    Serial.println("-----");
    received += 100;
    Serial.print("Rv ");
    Serial.println(received);
    for (int i = 0; i < 100 + 1; i++) {
      Serial.print("l ");
      Serial.println(dataBuffer1[i]);
    }
    Serial.println("-----");

    delayMicroseconds(1000);

    // Start timer
    timerWrite(timerTx, 0);
    timerStart(timerTx);
    timerFlag = true;


    // ✅ NEW: Stop when we’ve received the full file
    if (received >= totalSize) { //totalSize
      Serial.println("<END>");
      checkLen = false;
      break;
    }
  }
}
