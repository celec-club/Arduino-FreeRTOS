# FreeRTOS Serial PWM Controller Tutorial

## Overview

This project demonstrates a real-time PWM (Pulse Width Modulation) controller for ESP32 using FreeRTOS. The application receives numeric commands via serial communication and adjusts LED brightness accordingly, showcasing inter-task communication through queues.

## Architecture

The system consists of three main components:

1. **Serial Receiver Task** - Reads and parses serial input
2. **PWM Control Task** - Adjusts LED brightness based on received values
3. **FreeRTOS Queue** - Thread-safe communication channel between tasks

```
Serial Input (0-255) → [SerialRxTask] → [Queue] → [PwmTask] → LED Output
```

## Hardware Configuration

```cpp
#define PWM_PIN LED_BUILTIN  // Built-in LED pin
#define PWM_FREQ 5000        // 5 kHz PWM frequency
#define PWM_CH   0           // PWM channel 0
#define PWM_RES  8           // 8-bit resolution (0-255)
```

The ESP32's LEDC (LED Control) peripheral provides hardware PWM with:
- **Frequency**: 5000 Hz (sufficient for smooth LED brightness control)
- **Resolution**: 8-bit (256 discrete brightness levels)
- **Channel**: 0 (ESP32 has 16 channels available)

## FreeRTOS Queue Explanation

### What is a Queue?

A **queue** is a FreeRTOS primitive for thread-safe inter-task communication. Think of it as a pipe where one task can send data and another can receive it, without worrying about race conditions or synchronization issues.

```cpp
#define RX_QUEUE_LEN 10
QueueHandle_t pwmQueue;
```

### Queue Characteristics

- **Type-Safe**: Each queue stores items of a fixed size (`sizeof(int)` in our case)
- **FIFO**: First-In, First-Out ordering (like a real-world queue)
- **Thread-Safe**: Multiple tasks can safely send/receive without corruption
- **Blocking/Non-Blocking**: Operations can wait or return immediately

### Queue Creation

```cpp
pwmQueue = xQueueCreate(RX_QUEUE_LEN, sizeof(int));
```

**Parameters:**
- `RX_QUEUE_LEN` (10): Maximum number of items the queue can hold
- `sizeof(int)`: Size of each item in bytes

**Result:**
- Returns a handle to the queue if successful
- Returns NULL if creation fails (insufficient heap memory)

### Sending to Queue

```cpp
xQueueSend(pwmQueue, &value, 0);
```

**Parameters:**
- `pwmQueue`: Queue handle
- `&value`: Pointer to the data to send
- `0`: Maximum time to wait (0 = don't wait, drop if full)

**Behavior:**
- Copies the data into the queue
- Non-blocking (timeout = 0), so it never stalls the serial task
- If queue is full, the value is dropped

### Receiving from Queue

```cpp
xQueueReceive(pwmQueue, &v, portMAX_DELAY);
```

**Parameters:**
- `pwmQueue`: Queue handle
- `&v`: Pointer to where received data should be copied
- `portMAX_DELAY`: Wait forever if queue is empty

**Behavior:**
- Blocks indefinitely until data is available
- Copies data from queue to the variable `v`
- Returns `pdTRUE` on success

## Input Parsing Function

### Purpose

The `parse_int_line()` function robustly converts a string to an integer with extensive validation.

```cpp
static bool parse_int_line(const char *s, int *out)
```

### Step-by-Step Parsing Process

#### 1. Skip Leading Whitespace
```cpp
while (*s == ' ' || *s == '\t') s++;
```
Advances the pointer past any spaces or tabs at the beginning.

**Example:** `"  123"` → starts parsing at `"123"`

#### 2. Check for Empty String
```cpp
if (*s == '\0') return false;
```
Rejects empty strings or strings with only whitespace.

#### 3. Convert String to Long Integer
```cpp
char *end = NULL;
long v = strtol(s, &end, 10);
```

**`strtol()` Parameters:**
- `s`: String to parse
- `&end`: Output pointer to the first non-digit character
- `10`: Base 10 (decimal)

**Example:**
- Input: `"123abc"`
- `v` = 123
- `end` points to `"abc"`

#### 4. Validate Digits Were Parsed
```cpp
if (end == s) return false;
```
If `end` still points to the start, no digits were found.

**Example:** Input `"abc"` → rejects

#### 5. Skip Trailing Whitespace
```cpp
while (*end == ' ' || *end == '\t') end++;
```
Allows spaces after the number: `"123  "` is valid.

#### 6. Check for Extra Characters
```cpp
if (*end != '\0') return false;
```
Rejects strings with trailing non-whitespace characters.

**Example:** `"123abc"` → rejects (contaminated input)

#### 7. Range Validation
```cpp
if (v < INT_MIN || v > INT_MAX) return false;
```
Ensures the value fits in an `int` (important on platforms where `long` ≠ `int`).

#### 8. Success Path
```cpp
*out = (int)v;
return true;
```
Stores the validated integer in the output parameter.

### Why Such Rigorous Parsing?

1. **Safety**: Prevents invalid input from corrupting the PWM state
2. **User Feedback**: Distinguishes valid from invalid input
3. **Robustness**: Handles edge cases (overflow, malformed strings)
4. **Embedded Best Practice**: Never trust external input

## Serial Receiver Task

### Task Declaration

```cpp
void SerialRxTask(void *pv)
```

FreeRTOS tasks are functions with signature `void TaskName(void *pvParameters)`. The parameter allows passing data during task creation (unused here).

### Line Buffering Strategy

```cpp
#define MAX_LINE_LEN 32
static char buf[MAX_LINE_LEN];
int idx = 0;
```

**Why Line Buffering?**
- Serial data arrives character-by-character
- We need complete numbers before processing
- Newline (`\n`) signals a complete command

### Character Processing Loop

```cpp
for (;;) {  // Infinite loop - standard for FreeRTOS tasks
  while (Serial.available() > 0) {
    char c = (char)Serial.read();
```

**Two-Level Loop:**
1. **Outer loop**: Runs forever (tasks never return)
2. **Inner loop**: Processes all available characters before yielding

### Character Handling Logic

#### Skip Carriage Return
```cpp
if (c == '\r') continue;
```
Windows/Mac systems send `\r\n`, we only need `\n`.

#### Newline: Process Complete Line
```cpp
if (c == '\n') {
  buf[idx] = '\0';   // Null-terminate string
  
  int value;
  if (parse_int_line(buf, &value)) {
    xQueueSend(pwmQueue, &value, 0);
  } else {
    Serial.print("Bad number: ");
    Serial.println(buf);
  }
  
  idx = 0; // Reset for next line
}
```

**Flow:**
1. Terminate the string
2. Attempt parsing
3. If valid → send to queue
4. If invalid → print error message
5. Reset buffer index

#### Regular Character: Add to Buffer
```cpp
else {
  if (idx < (MAX_LINE_LEN - 1)) {
    buf[idx++] = c;
  } else {
    idx = 0; // Overflow protection
  }
}
```

**Buffer Overflow Protection:**
- Prevents writing beyond array bounds
- Resets on overflow (discards line)
- Reserves 1 byte for null terminator

### Task Delay

```cpp
vTaskDelay(pdMS_TO_TICKS(10));
```

**Purpose:**
- Yields CPU to other tasks
- Prevents busy-waiting (100% CPU usage)
- Checks serial every 10ms (sufficient for human input)

**`pdMS_TO_TICKS(ms)`**: Converts milliseconds to FreeRTOS ticks (portable across tick frequencies)

## PWM Control Task

### Task Declaration

```cpp
void PwmTask(void *pv)
```

This task runs independently, waiting for commands from the queue.

### ESP32 PWM Setup

```cpp
ledcSetup(PWM_CH, PWM_FREQ, PWM_RES);
ledcAttachPin(PWM_PIN, PWM_CH);
```

**LEDC Functions:**

1. **`ledcSetup(channel, frequency, resolution)`**
   - Configures a PWM channel
   - Sets frequency and bit resolution
   - Returns actual frequency achieved

2. **`ledcAttachPin(pin, channel)`**
   - Connects GPIO pin to PWM channel
   - Multiple pins can use the same channel

### Main Processing Loop

```cpp
for (;;) {
  if (xQueueReceive(pwmQueue, &v, portMAX_DELAY) == pdTRUE) {
```

**Blocking Receive:**
- `portMAX_DELAY`: Task sleeps until data arrives
- Energy efficient - no CPU usage while waiting
- Automatically wakes when queue has data

### Value Clamping

```cpp
if (v < 0) v = 0;
if (v > 255) v = 255;
```

**Why Clamp?**
- PWM resolution is 8-bit (0-255 range)
- User might send invalid values
- Clamping prevents undefined behavior

### PWM Output

```cpp
ledcWrite(PWM_CH, v);
```

Sets the duty cycle:
- **0**: 0% duty (LED off)
- **128**: 50% duty (half brightness)
- **255**: 100% duty (full brightness)

### User Feedback

```cpp
Serial.print("PWM set to ");
Serial.println(v);
```

Confirms the command was processed, helping users debug their input.

## Application Initialization

### Setup Function

```cpp
void setup() {
  Serial.begin(115200);
```

Initializes serial communication at 115200 baud (fast enough for responsive interaction).

### Queue Creation

```cpp
pwmQueue = xQueueCreate(RX_QUEUE_LEN, sizeof(int));
if (!pwmQueue) {
  Serial.println("Queue create failed");
  while (1) {}  // Halt on failure
}
```

**Critical Check:** If queue creation fails (out of memory), halt the system. Running without the queue would cause race conditions.

### Task Creation

```cpp
xTaskCreatePinnedToCore(SerialRxTask, "SerialRx", 4096, NULL, 2, NULL, 1);
xTaskCreatePinnedToCore(PwmTask,      "PWM",      4096, NULL, 1, NULL, 1);
```

**Parameters:**
1. **Task Function**: Pointer to task function
2. **Name**: String identifier for debugging
3. **Stack Size**: 4096 bytes (sufficient for local variables and call stack)
4. **Parameters**: NULL (no data passed to tasks)
5. **Priority**: SerialRx=2 (higher), PWM=1 (lower)
6. **Task Handle**: NULL (we don't need to reference the tasks)
7. **Core ID**: 1 (run on core 1, leaving core 0 for WiFi/system tasks)

**Priority Strategy:**
- Serial task has higher priority to prevent input buffer overflow
- PWM task can wait since LED updates aren't time-critical

### Loop Function

```cpp
void loop() {}
```

Empty because all work is done by FreeRTOS tasks. The Arduino loop() becomes unnecessary.

## Usage Instructions

### 1. Upload the Code

```bash
pio run --target upload
```

### 2. Open Serial Monitor

```bash
pio device monitor -b 115200
```

### 3. Send Commands

Type a number (0-255) and press Enter:

```
100↵         → LED at ~39% brightness
255↵         → LED at 100% brightness
0↵           → LED off
128↵         → LED at 50% brightness
abc↵         → Error: "Bad number: abc"
```

### 4. Observe Feedback

```
PWM set to 100
PWM set to 255
PWM set to 0
PWM set to 128
Bad number: abc
```

## Key Concepts Demonstrated

### 1. Task-Based Architecture
- Separation of concerns (input vs. output)
- Each task has a single, clear responsibility
- Independent execution with priority-based scheduling

### 2. Inter-Task Communication
- Queues provide safe data exchange
- No shared variables or mutexes needed
- Decoupling allows independent development/testing

### 3. Real-Time Responsiveness
- Task delays allow CPU sharing
- Priority ensures critical tasks run first
- Blocking operations (queue receive) are energy-efficient

### 4. Robust Input Handling
- Comprehensive parsing with validation
- Buffer overflow protection
- User-friendly error messages

### 5. Hardware Abstraction
- ESP32 LEDC peripheral for PWM
- Arduino API for portability
- Clean separation of hardware and logic

## Possible Enhancements

1. **Multiple PWM Channels**: Control multiple LEDs independently
2. **Command Language**: Support commands like `SET 0 255`, `FADE 0 255 1000`
3. **Smooth Transitions**: Gradually fade between values
4. **Presets**: Store and recall brightness settings
5. **Status Query**: Command to read current PWM values
6. **Error Counting**: Track and report malformed commands

## Troubleshooting

### Queue Creation Fails
- **Symptom**: System halts with "Queue create failed"
- **Cause**: Insufficient heap memory
- **Solution**: Reduce task stack sizes or queue length

### Serial Input Ignored
- **Symptom**: No response to typed commands
- **Cause**: Wrong baud rate or line ending
- **Solution**: Set serial monitor to 115200 baud, newline (NL) line ending

### LED Doesn't Change
- **Symptom**: Serial feedback appears but LED brightness unchanged
- **Cause**: Wrong pin definition or hardware issue
- **Solution**: Verify `PWM_PIN` matches your hardware, check LED connection

### System Crashes
- **Symptom**: Random resets or watchdog timeouts
- **Cause**: Stack overflow in tasks
- **Solution**: Increase stack size in `xTaskCreatePinnedToCore` (try 8192)

## Conclusion

This project showcases professional embedded systems development practices:

- **Modularity**: Clear separation between components
- **Robustness**: Comprehensive error handling
- **Efficiency**: Event-driven architecture with minimal CPU usage
- **Scalability**: Easy to add new tasks or functionality

Understanding these patterns prepares you for complex real-time systems in robotics, IoT, and industrial automation.

---

**Author**: ibrahim khadraoui & Claude Sonnet 4.5 
**Platform**: ESP32 with PlatformIO  
**Framework**: Arduino + FreeRTOS  
**License**: Open Source
