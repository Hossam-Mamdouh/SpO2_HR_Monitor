//
//   FILE:  heartRate.cpp
//   SparkFun MAX30105 Particle Sensor Library
//   Heart rate calculation implementation
//

#include "heartRate.h"

// Global variables for heart rate calculation
byte rateArray[RATE_ARRAY_SIZE]; // Array of heart rates
byte rateArrayIndex = 0;
unsigned long lastBeat = 0;
int beatsPerMinute = 0;
byte beatAvg = 0;

// Heart rate calculation variables
static const int16_t IR_HEART_RATE_THRESHOLD = 100; // Minimum change required for a beat
static int16_t lastIRValue = 0;
static bool beatDetected = false;
static unsigned long beatTimeStamp = 0;

//
// Check if a beat occurred
//
bool checkForBeat(int32_t sample) {
  bool beatDetectedFlag = false;
  
  // Convert sample to manageable number
  int16_t IRValue = sample / 1000;
  
  // Calculate the change from last sample
  int16_t delta = IRValue - lastIRValue;
  lastIRValue = IRValue;
  
  // Look for a significant change that indicates a heartbeat
  if (delta > IR_HEART_RATE_THRESHOLD) {
    // Record the time of this beat
    unsigned long currentTime = millis();
    
    // Calculate time between beats
    if (lastBeat != 0) {
      unsigned long deltaTime = currentTime - lastBeat;
      
      // Reasonable heart rate range: 30-200 BPM
      // This corresponds to 300-2000ms between beats
      if (deltaTime > 300 && deltaTime < 2000) {
        // Calculate BPM
        int currentBPM = 60000 / deltaTime;
        
        if (currentBPM < 255 && currentBPM > 20) {
          // Store valid heart rate in array
          rateArray[rateArrayIndex++] = (byte)currentBPM;
          rateArrayIndex %= RATE_ARRAY_SIZE;
          
          // Take average of readings to smooth the result
          long total = 0;
          for (byte i = 0; i < RATE_ARRAY_SIZE; i++) {
            total += rateArray[i];
          }
          beatsPerMinute = total / RATE_ARRAY_SIZE;
          beatAvg = beatsPerMinute;
          
          beatDetectedFlag = true;
        }
      }
    }
    
    lastBeat = currentTime;
  }
  
  return beatDetectedFlag;
}

//
// Given an array and the size of the array, calculate the average
//
int16_t averageValue(int16_t *pArray, byte arraySize) {
  long total = 0;
  for (byte i = 0; i < arraySize; i++) {
    total += pArray[i];
  }
  return (total / arraySize);
}