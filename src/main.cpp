#include <Arduino.h>

#define LED_PIN 2

// Declare Mutex for serial printing (optional, for thread safety)
SemaphoreHandle_t serialMutex;
SemaphoreHandle_t ledMutex;

// Declare task handle
TaskHandle_t BlinkTaskHandle = NULL;
TaskHandle_t BlinkFastTaskHandle = NULL;

// Declare task functions
void BlinkTask(void* parameter) {
  for (;;) {  // Infinite loop
    xSemaphoreTake(ledMutex, portMAX_DELAY);
    xSemaphoreTake(serialMutex, portMAX_DELAY);
    digitalWrite(LED_PIN, HIGH);
    Serial.println("BlinkTask: LED ON");
    vTaskDelay(1000 / portTICK_PERIOD_MS);  // 1000ms
    digitalWrite(LED_PIN, LOW);
    Serial.println("BlinkTask: LED OFF");
    vTaskDelay(1000 / portTICK_PERIOD_MS);
    Serial.print("BlinkTask running on core ");
    Serial.println(xPortGetCoreID());
    xSemaphoreGive(serialMutex);
    xSemaphoreGive(ledMutex);
  }
}

void BlinkFastTask(void* parameter) {
  for (;;) {  // Infinite loop
    xSemaphoreTake(ledMutex, portMAX_DELAY);
    xSemaphoreTake(serialMutex, portMAX_DELAY);
    digitalWrite(LED_PIN, HIGH);
    Serial.println("BlinkFastTask: LED ON");
    vTaskDelay(250 / portTICK_PERIOD_MS);  // 250ms
    digitalWrite(LED_PIN, LOW);
    Serial.println("BlinkFastTask: LED OFF");
    vTaskDelay(250 / portTICK_PERIOD_MS);
    Serial.print("BlinkFastTask running on core ");
    Serial.println(xPortGetCoreID());
    xSemaphoreGive(serialMutex);
    xSemaphoreGive(ledMutex);
  }
}

void setup() {
  Serial.begin(115200);

  pinMode(LED_PIN, OUTPUT);

  serialMutex = xSemaphoreCreateMutex();
  ledMutex = xSemaphoreCreateMutex();

  xTaskCreatePinnedToCore(BlinkTask,         // Task function
                          "BlinkTask",       // Task name
                          10000,             // Stack size (bytes)
                          NULL,              // Parameters
                          1,                 // Priority
                          &BlinkTaskHandle,  // Task handle
                          1                  // Core 1
  );

  xTaskCreatePinnedToCore(BlinkFastTask,         // Task function
                          "BlinkFastTask",       // Task name
                          10000,                 // Stack size (bytes)
                          NULL,                  // Parameters
                          1,                     // Priority
                          &BlinkFastTaskHandle,  // Task handle
                          1                      // Core 0
  );

  Serial.println("Setup complete");
}

void loop() {
  // Empty because FreeRTOS scheduler runs the task
}
