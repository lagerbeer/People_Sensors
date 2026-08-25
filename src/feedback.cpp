#include "feedback.h"
#include "config.h"

static bool buzzerEnabled = true;
static bool lastPresence = false;
static bool beeping = false;
static uint32_t beepOffAt = 0;

static void buzzerOn() {
  if (BUZZER_IS_PASSIVE) {
    tone(BUZZER_PIN, BUZZER_TONE_HZ);
  } else {
    digitalWrite(BUZZER_PIN, BUZZER_ACTIVE_HIGH ? HIGH : LOW);
  }
}

static void buzzerOff() {
  if (BUZZER_IS_PASSIVE) {
    noTone(BUZZER_PIN);
  } else {
    digitalWrite(BUZZER_PIN, BUZZER_ACTIVE_HIGH ? LOW : HIGH);
  }
}

void feedbackBegin() {
  pinMode(LED_PIN, OUTPUT);
  pinMode(BUZZER_PIN, OUTPUT);
  digitalWrite(LED_PIN, LOW);
  buzzerOff();
}

void feedbackSetPresence(bool present) {
  digitalWrite(LED_PIN, present ? HIGH : LOW);
  if (present && !lastPresence && buzzerEnabled) {
    buzzerOn();
    beeping = true;
    beepOffAt = millis() + BUZZER_BEEP_MS;
  }
  lastPresence = present;
}

void feedbackSetBuzzerEnabled(bool enabled) {
  buzzerEnabled = enabled;
}

bool feedbackBuzzerEnabled() {
  return buzzerEnabled;
}

void feedbackLoop() {
  if (beeping && (int32_t)(millis() - beepOffAt) >= 0) {
    buzzerOff();
    beeping = false;
  }
}
