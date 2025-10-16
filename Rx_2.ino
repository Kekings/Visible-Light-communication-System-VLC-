
#include "driver/adc.h"

adc1_channel_t photoPin_data[4] = {
  ADC1_CHANNEL_7,  // GPIO35
  ADC1_CHANNEL_6,  // GPIO34
  ADC1_CHANNEL_3,  // GPIO39
  ADC1_CHANNEL_0   // GPIO36
};


unsigned int phasePeriod = 500;   // expected bit period in µs
const unsigned long analogThreshold = 100;  // adjust for your sensor
// ==================================================
volatile uint8_t currentByte = 0;
volatile unsigned long t1, t2;
volatile unsigned long dt = 0;
volatile int cnt = 0;
volatile int cnt2 = 0;
volatile bool flag = true;
hw_timer_t * timerRx = NULL;
hw_timer_t * timerON = NULL;
volatile bool prevLightState[4] = {false, false, false, false};
volatile bool currentLightState[4];

uint8_t preambleRef[4] = {240, 240, 240, 240};
uint8_t preambleBuffer[4];
uint8_t preambleCnt = 0;
bool preambleChk = false;
uint8_t lengthBuffer[4];
bool lengthChk = false;
const uint8_t blockSize = 100;
uint8_t frameBuffer[blockSize];
volatile int lenSize = 4;
volatile int cnt3 = 0;
volatile int sendLen = 100;


#define LENGTH_START_1  0xA1
#define LENGTH_START_2  0xB2
#define LENGTH_END      0xEE
#define FRAME_START_1   0xAA
#define FRAME_START_2   0x55
#define FRAME_END       0xFF

// =======================================
// Receive data via 4 Channels (function)
// =======================================
void IRAM_ATTR receiveBits(){
// ====================================
  // Read Photo pin value
  currentLightState[0] = (adc1_get_raw(photoPin_data[0]) < analogThreshold);
  currentLightState[1] = (adc1_get_raw(photoPin_data[1]) < analogThreshold);
  currentLightState[2] = (adc1_get_raw(photoPin_data[2]) < analogThreshold);
  currentLightState[3] = (adc1_get_raw(photoPin_data[3]) < analogThreshold);
// ========================================================

  // if (cnt2 % 2 == 1){
    //==========================================
    // Main OOK Logic
    uint8_t nibble = 0;
    nibble |= (currentLightState[0] ? 1 << 3 : 0);
    nibble |= (currentLightState[1] ? 1 << 2 : 0);
    nibble |= (currentLightState[2] ? 1 << 1 : 0);
    nibble |= (currentLightState[3] ? 1 << 0 : 0);

    // Shift previous nibble left 4 bits and append
    currentByte = (currentByte << 4) | nibble;
    cnt++;
    cnt3++;
    // Skip the first Byte
    if (cnt3==2){cnt=0; currentByte=0;}
    // Reset timer after Each block
    if (cnt3 == (blockSize + 2) * 2){
      cnt3 = 0;
      cnt = 0;
      timerStop(timerRx);
      timerWrite(timerON, 50);
      timerStart(timerON);
      flag = false;
    }
  // }
  // cnt2++;
}


// ==================================
// Recieve start signal (function)
// ==================================
void startSignalRecv(){
  // ====================================
  // Read Photo pin value
  currentLightState[0] = (adc1_get_raw(photoPin_data[0]) < analogThreshold);
  currentLightState[1] = (adc1_get_raw(photoPin_data[1]) < analogThreshold);
  currentLightState[2] = (adc1_get_raw(photoPin_data[2]) < analogThreshold);
  currentLightState[3] = (adc1_get_raw(photoPin_data[3]) < analogThreshold);

  if (currentLightState[0] || currentLightState[1] || currentLightState[2] || currentLightState[3]){
    // Start Rx timer immidietly
    // timerWrite(timerRx, phasePeriod);
    // timerStart(timerRx);
    // Continue with a head time of 120 us
    timerStop(timerRx);
    timerWrite(timerRx, (phasePeriod/2) + 50); // (phasePeriod/2)+
    timerStart(timerRx);
    // Stop timerON
    timerStop(timerON);
  }
}


// ==================================
// VOID SETUP
// ==================================
void setup() {
  // put your setup code here, to run once:
  Serial.begin(115200);

  // ===========================================================
  // Configure ADC channels
  // ===========================================================
  adc1_config_width(ADC_WIDTH_BIT_12); // 12-bit resolution (0–4095)
  adc1_config_channel_atten(ADC1_CHANNEL_7, ADC_ATTEN_DB_11);
  adc1_config_channel_atten(ADC1_CHANNEL_6, ADC_ATTEN_DB_11);
  adc1_config_channel_atten(ADC1_CHANNEL_3, ADC_ATTEN_DB_11);
  adc1_config_channel_atten(ADC1_CHANNEL_0, ADC_ATTEN_DB_11);
  // ===========================================================

  //====================================================
  //Rx timer
  timerRx = timerBegin(1000000);
  // Attach ISR
  timerAttachInterrupt(timerRx, &receiveBits);
  timerAlarm(timerRx, phasePeriod, true, 0);
  
  // Signal Timer
  timerON = timerBegin(1000000);
  //attach ISR
  timerAttachInterrupt(timerON, &startSignalRecv);
  timerAlarm(timerON, 50, true, 0);
  //=====================================================

  // Stop Rx timer
  timerStop(timerRx);
  // Start signal Timer
  timerStart(timerON);
  
  // ========================================
  //Serial.println("Receiver is Ready...");
}



// ==================================
// VOID LOOP
// ==================================
int cnt4 = 0;
uint32_t countFrameLen = 0;
uint16_t lengthCnt = 0;
void loop() {
  // ====================================================
  // Receive Main frame Data
  // ====================================================
  if (cnt == 2) {
    frameBuffer[cnt4] = currentByte;
    //Serial.print(countFrameLen); Serial.println(frameBuffer[cnt4]);
    cnt4++;
    cnt = 0;      
    //Serial.println(currentByte);
    currentByte = 0;
    countFrameLen += 2;

    if (cnt4 == blockSize){
      // //===========================================================
      Serial.write(FRAME_START_1);
      Serial.write(FRAME_START_2);
      Serial.write(frameBuffer, sizeof(frameBuffer));
      Serial.write(FRAME_END);
      cnt4 = 0;
      // //===========================================================
      // Serial.println("------");
      // //Serial.print("Rv "); Serial.println(countFrameLen);
      // for (int i=0; i<blockSize; i++){
      //   Serial.print("l "); Serial.println(frameBuffer[i]);
      // }
      memset(frameBuffer, 0, sizeof(frameBuffer));
      //Serial.println("------");
    }
  }
}
