#pragma once
#include <Arduino.h>

void feedbackBegin();
void feedbackSetPresence(bool present); // drives the LED; beeps once on CLEAR->PRESENT if enabled
void feedbackSetBuzzerEnabled(bool enabled);
bool feedbackBuzzerEnabled();
void feedbackLoop(); // non-blocking beep timing, call every loop()
