#include <Arduino.h>

#define RX_QUEUE_LEN   10
#define MAX_LINE_LEN   32

#define PWM_PIN LED_BUILTIN
#define PWM_FREQ 5000
#define PWM_CH   0
#define PWM_RES  8   // 0..255

QueueHandle_t pwmQueue;

static bool parse_int_line(const char *s, int *out) {
  // Skip leading spaces
  while (*s == ' ' || *s == '\t') s++;

  if (*s == '\0') return false;

  char *end = NULL;
  long v = strtol(s, &end, 10);

  // No digits parsed
  if (end == s) return false;

  // Skip trailing spaces
  while (*end == ' ' || *end == '\t') end++;

  // If not end-of-string, there were extra chars like "123abc"
  if (*end != '\0') return false;

  // Range-check to int
  if (v < INT_MIN || v > INT_MAX) return false;

  *out = (int)v;
  return true;
}

void SerialRxTask(void *pv) {
  static char buf[MAX_LINE_LEN];
  int idx = 0;

  for (;;) {
    while (Serial.available() > 0) {
      char c = (char)Serial.read();
      if (c == '\r') continue;

      if (c == '\n') {
        buf[idx] = '\0';   // finalize line

        int value;
        if (parse_int_line(buf, &value)) {
          xQueueSend(pwmQueue, &value, 0); // drop if full
        } else {
          Serial.print("Bad number: ");
          Serial.println(buf);
        }

        idx = 0; // reset buffer for next line
      } else {
        if (idx < (MAX_LINE_LEN - 1)) {
          buf[idx++] = c;
        } else {
          // overflow -> reset
          idx = 0;
        }
      }
    }

    vTaskDelay(pdMS_TO_TICKS(10));
  }
}

void PwmTask(void *pv) {
  int v;

  // ESP32 LEDC PWM setup
  ledcSetup(PWM_CH, PWM_FREQ, PWM_RES);
  ledcAttachPin(PWM_PIN, PWM_CH);

  for (;;) {
    if (xQueueReceive(pwmQueue, &v, portMAX_DELAY) == pdTRUE) {
      // Clamp to PWM resolution (8-bit -> 0..255)
      if (v < 0) v = 0;
      if (v > 255) v = 255;

      ledcWrite(PWM_CH, v);

      Serial.print("PWM set to ");
      Serial.println(v);
    }
  }
}

void setup() {
  Serial.begin(115200);

  pwmQueue = xQueueCreate(RX_QUEUE_LEN, sizeof(int));
  if (!pwmQueue) {
    Serial.println("Queue create failed");
    while (1) {}
  }

  xTaskCreatePinnedToCore(SerialRxTask, "SerialRx", 4096, NULL, 2, NULL, 1);
  xTaskCreatePinnedToCore(PwmTask,      "PWM",      4096, NULL, 1, NULL, 1);
}

void loop() {}