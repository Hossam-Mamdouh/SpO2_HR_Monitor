//
//   FILE:  heartRate.h
//   SparkFun MAX30105 Particle Sensor Library
//   This library provides heart rate calculation algorithms
//

#ifndef HEART_RATE_H
#define HEART_RATE_H

#include <Arduino.h>

const byte RATE_ARRAY_SIZE = 4; // Increase this for more averaging. 4 is good.
const uint16_t FINGER_ON = 50000;   // IR threshold for finger detection
const uint16_t FINGER_OFF = 30000;  // IR threshold for finger removal

// Heart rate calculation function
int16_t averageValue(int16_t *pArray, byte arraySize);
bool checkForBeat(int32_t sample);

// Variables for heart rate calculation
extern byte rateArray[RATE_ARRAY_SIZE]; // Array of heart rates
extern byte rateArrayIndex;
extern unsigned long lastBeat;
extern int beatsPerMinute;
extern byte beatAvg;

#endif