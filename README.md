# FreeRTOS Mutex Protection Tutorial

## Overview

This project demonstrates proper **mutex-based synchronization** in FreeRTOS to prevent race conditions when multiple tasks access a shared resource. Two tasks with different priorities safely write to the serial port using a mutex, ensuring that multi-line log messages remain atomic and uncorrupted.

## The Solution: Mutual Exclusion (Mutex)

A **mutex** (mutual exclusion) is a synchronization primitive that ensures only one task can access a shared resource at a time. Tasks must "take" (lock) the mutex before accessing the resource and "give" (unlock) it when done.

## Architecture

The system consists of two concurrent tasks protected by a mutex:

1. **Task1** - Lower priority task (Priority 1)
2. **Task2** - Higher priority task (Priority 2)
3. **Shared Resource** - Serial port (protected by mutex)
4. **Mutex** - Synchronization primitive ensuring mutual exclusion

```
Task1 (Priority 1) ──┐
                      ├──→ [Mutex] ──→ Serial Output (PROTECTED!)
Task2 (Priority 2) ──┘
```

## What This Code Demonstrates

### Mutex-Protected Critical Sections

Both tasks use a mutex to protect their multi-line log sequences:

```
Task1: Take mutex → "Logging from Task 1" → delay → "End of log from Task 1" → Give mutex
Task2: Take mutex → "Logging from Task 2" → delay → "End of log from Task 2" → Give mutex
```

**With Mutex Protection:**
```
Task1: Logging from Task 1
Task1: End of log from Task 1
Task2: Logging from Task 2
Task2: End of log from Task 2
```

The messages are **never interleaved** because each task holds the mutex during its entire logging operation.

## Hardware Configuration

```cpp
#define MUTEX_TIMEOUT 5000  // 5 second timeout for mutex acquisition
```

This constant defines how long a task will wait to acquire the mutex before giving up.

## Mutex Declaration and Creation

### Global Mutex Handle

```cpp
SemaphoreHandle_t serialMutex = NULL;
```

**`SemaphoreHandle_t`**: FreeRTOS type for mutex/semaphore handles
- Initialized to `NULL` before creation
- Acts as a reference to the mutex object
- Must be accessible to all tasks that need the mutex

## Task Implementation

### Task 1: Mutex-Protected Lower Priority Task

```cpp
void Task1(void* parameter) {
  for (;;) {
    if (xSemaphoreTake(serialMutex, MUTEX_TIMEOUT)) {
      Serial.println("Task1: Logging from Task 1");
      vTaskDelay(1000 / portTICK_PERIOD_MS);
      Serial.println("Task1: End of log from Task 1");
      xSemaphoreGive(serialMutex);
    }
    vTaskDelay(5000 / portTICK_PERIOD_MS);
  }
}
```

**Critical Section Flow:**
1. **Attempt to take mutex** (wait up to 5 seconds)
2. **If successful**: Execute protected code
3. **Print first message**
4. **Wait 1 second** (still holding mutex)
5. **Print second message**
6. **Release mutex**
7. **Wait 5 seconds** before next iteration

**Priority:** 1 (lower priority)

### Task 2: Mutex-Protected Higher Priority Task

```cpp
void Task2(void* parameter) {
  for (;;) {
    if (xSemaphoreTake(serialMutex, MUTEX_TIMEOUT)) {
      Serial.println("Task2: Logging from Task 2");
      vTaskDelay(800 / portTICK_PERIOD_MS);
      Serial.println("Task2: End of log from Task 2");
      xSemaphoreGive(serialMutex);
    }
    vTaskDelay(3000 / portTICK_PERIOD_MS);
  }
}
```

**Timing:**
- Protected section: 800ms between prints
- Loop interval: 3000ms (3 seconds)

**Priority:** 2 (higher priority - but still respects mutex)

## Understanding Mutex Operations

### Taking (Locking) the Mutex

```cpp
if (xSemaphoreTake(serialMutex, MUTEX_TIMEOUT)) {
  // Critical section - exclusive access guaranteed
}
```

**`xSemaphoreTake(mutex, timeout)`**

**Parameters:**
- `serialMutex`: Handle to the mutex
- `MUTEX_TIMEOUT`: Maximum wait time in ticks (5000ms)

**Return Value:**
- `pdTRUE`: Successfully acquired the mutex
- `pdFALSE`: Timeout expired without acquiring

**Behavior:**
1. **If mutex is available**: Immediately takes it and returns `pdTRUE`
2. **If mutex is held by another task**: Blocks (waits) up to timeout duration
3. **If timeout expires**: Returns `pdFALSE`, critical section is skipped
4. **Priority Inheritance**: Automatically prevents priority inversion (explained below)

### Giving (Unlocking) the Mutex

```cpp
xSemaphoreGive(serialMutex);
```

**Purpose:**
- Releases the mutex for other tasks to acquire
- Must be called by the same task that took it
- Should always be called after taking (use if-statement to ensure this)

**Best Practice:**
```cpp
if (xSemaphoreTake(mutex, timeout)) {
  // Critical section
  xSemaphoreGive(mutex);  // Always give after take
}
```

### Why Use a Timeout?

```cpp
#define MUTEX_TIMEOUT 5000  // 5 seconds
```

**Advantages:**
1. **Deadlock Prevention**: Task won't wait forever if something goes wrong
2. **Graceful Degradation**: Task can skip the operation and continue
3. **Debugging**: Long waits indicate potential issues

**Alternative Values:**
- `0`: Non-blocking (return immediately if unavailable)
- `portMAX_DELAY`: Wait forever (risky but sometimes appropriate)
- Custom value: Application-specific timeout

## Priority Inheritance: Solving Priority Inversion

### The Priority Inversion Problem

Consider this scenario without priority inheritance:

```
Task1 (Priority 1) holds the mutex
Task3 (Priority 3) wants the mutex → must wait
Task2 (Priority 2) preempts Task1 → Task3 still waiting!
```

Result: **High-priority Task3 is blocked by medium-priority Task2** (priority inversion)

### How FreeRTOS Mutexes Solve This

When Task1 holds the mutex and Task2 tries to take it:

1. Task2 (higher priority) blocks on the mutex
2. FreeRTOS **temporarily raises Task1's priority** to match Task2
3. Task1 finishes quickly and releases the mutex
4. Task1's priority returns to normal
5. Task2 acquires the mutex and proceeds

This is **priority inheritance**, and it happens automatically with FreeRTOS mutexes!

### Mutexes vs. Semaphores

**Mutexes** (used in this code):
- ✅ Priority inheritance
- ✅ Must be given by the same task that took it
- ✅ Prevents priority inversion
- Use for: Protecting shared resources

**Binary Semaphores** (not used here):
- ❌ No priority inheritance
- ✅ Can be given by any task
- Use for: Task synchronization, signaling

## Application Initialization

### Setup Function

```cpp
void setup() {
  Serial.begin(115200);
  delay(1000);
  Serial.println("Starting FreeRTOS");
```

**Initialization Steps:**
1. Opens serial communication at 115200 baud
2. Waits 1 second for serial port stability
3. Prints startup message

### Mutex Creation

```cpp
serialMutex = xSemaphoreCreateMutex();
if (serialMutex == NULL) {
  Serial.println("Failed to create mutex!");
  while (1);
}
```

**`xSemaphoreCreateMutex()`**
- Creates a mutex object in heap memory
- Returns handle on success, `NULL` on failure
- Failure causes: Insufficient heap memory

**Critical Check:**
- Always verify mutex creation succeeded
- System halts if creation fails (safer than continuing without protection)
- Production code might handle this more gracefully

### Why Check for NULL?

```cpp
if (serialMutex == NULL) {
  while (1);  // Infinite loop - halt system
}
```

**Reasoning:**
1. **Safety**: Running without the mutex would cause race conditions
2. **Fail-Fast**: Makes the problem obvious during development
3. **Embedded Best Practice**: Never silently ignore allocation failures

**Alternative Approaches:**
- Reset the system: `ESP.restart()`
- Log error and disable features
- Use static allocation (no failure possible)

### Creating Tasks

```cpp
xTaskCreatePinnedToCore(Task1, "Task1", 3000, NULL, 1, NULL, 1);
xTaskCreatePinnedToCore(Task2, "Task2", 3000, NULL, 2, NULL, 1);
```

Both tasks are created with the same parameters as before, but now they use the shared mutex for synchronization.

## Task Creation Parameters

### Parameter Breakdown

#### 1. Task Function (`Task1`, `Task2`)
Pointer to the function that will run as a task. Must have signature:
```cpp
void TaskName(void* parameter)
```

#### 2. Task Name (`"Task1"`, `"Task2"`)
- String identifier for debugging
- Visible in task lists and debuggers  
- Maximum 16 characters (configurable)

#### 3. Stack Size (`3000`)
- Bytes allocated for task's stack
- Stores local variables, function call stack, and context
- **Too small** → Stack overflow crashes
- **Too large** → Wastes precious RAM

**How to Choose:**
- Simple tasks: 1024-2048 bytes
- Tasks with local buffers: 3000-4096 bytes
- Tasks with recursion or deep calls: 8192+ bytes

#### 4. Task Parameters (`NULL`)
- Pointer to data passed to the task
- Allows customization without global variables
- `NULL` means no parameters needed

#### 5. Priority (`1` or `2`)
- Determines scheduling order
- Higher number = higher priority
- Task2 (priority 2) can preempt Task1 (priority 1)
- **But**: Task2 still respects the mutex!

#### 6. Task Handle (`NULL`)
- Would store reference to the task
- Useful for suspending/deleting tasks later
- `NULL` = we don't need to reference them

#### 7. Core ID (`1`)
- ESP32-specific: pins task to core 1
- Core 0: System/WiFi tasks
- Core 1: Application tasks (recommended)

## How the Mutex Prevents Race Conditions

### Without Mutex (Race Condition)

```
Time    Task1 (Pri 1)                Task2 (Pri 2)
-----   --------------------------   ---------------------------
0ms     "Logging from Task 1"
        [delay 1000ms]
800ms                                 "Logging from Task 2"    ← PREEMPTS!
                                      [delay 800ms]
1000ms  "End of log from Task 1"     
        [delay 5000ms]
1600ms                                "End of log from Task 2"
```

**Result**: Messages interleaved ❌

### With Mutex (Protected)

```
Time    Task1 (Pri 1)                Task2 (Pri 2)
-----   --------------------------   ---------------------------
0ms     Take mutex ✓
        "Logging from Task 1"
800ms                                 Try to take mutex... BLOCKED
1000ms  "End of log from Task 1"
        Give mutex ✓
1000ms                                Take mutex ✓ (unblocked)
                                      "Logging from Task 2"
1800ms                                "End of log from Task 2"
                                      Give mutex ✓
```

**Result**: Messages never interleaved ✅

### Key Observation

Even though Task2 has **higher priority**, it **cannot** interrupt Task1's critical section because Task1 holds the mutex. Task2 must wait until Task1 releases it.

## Mutex State Machine

```
         xSemaphoreCreateMutex()
                  │
                  ↓
         ┌────────────────┐
         │   Available    │ ←─────────┐
         │  (No Owner)    │           │
         └────────┬───────┘           │
                  │                   │
     xSemaphoreTake() succeeds        │
                  │                   │
                  ↓                   │
         ┌────────────────┐           │
         │     Taken      │           │
         │ (Task owns it) │           │
         └────────┬───────┘           │
                  │                   │
         xSemaphoreGive()             │
                  │                   │
                  └───────────────────┘
```

**Other tasks calling `xSemaphoreTake()` while mutex is taken:**
- Enter **Blocked** state
- Wait in priority order
- Wake when mutex becomes available

## Loop Function

```cpp
void loop() {}
```

**Why Empty?**

In FreeRTOS applications, all work is done by tasks. The `loop()` function is no longer needed but must exist for Arduino compatibility.

Behind the scenes:
- The scheduler runs continuously
- Tasks are switched based on priority and state
- `loop()` would run as the lowest-priority task (idle)

## Expected Output

### Console Output (With Mutex Protection)

```
Starting FreeRTOS
Task1: Logging from Task 1
Task1: End of log from Task 1
Task2: Logging from Task 2
Task2: End of log from Task 2
Task1: Logging from Task 1
Task1: End of log from Task 1
Task2: Logging from Task 2
Task2: End of log from Task 2
...
```

Notice how each task's two-line log message is **always kept together** - they never interleave. This is the mutex doing its job!

### Comparison: Before vs. After

**Without Mutex (Race Condition):**
```
Task1: Logging from Task 1
Task2: Logging from Task 2     ← INTERLEAVED
Task1: End of log from Task 1
Task2: End of log from Task 2
```

**With Mutex (Protected):**
```
Task1: Logging from Task 1
Task1: End of log from Task 1  ← COMPLETE
Task2: Logging from Task 2
Task2: End of log from Task 2  ← COMPLETE
```

## Usage Instructions

### 1. Build the Project

```bash
pio run
```

### 2. Upload to ESP32

```bash
pio run --target upload
```

### 3. Open Serial Monitor

```bash
pio device monitor -b 115200
```

Or use the PlatformIO serial monitor in VS Code.

### 4. Observe the Race Condition

Watch how the output from Task1 and Task2 becomes interleaved, demonstrating the lack of synchronization.

## Common Mutex Patterns

### Pattern 1: Simple Lock/Unlock

```cpp
if (xSemaphoreTake(mutex, timeout)) {
  // Critical section
  xSemaphoreGive(mutex);
}
```

**Use when**: Single operation needs protection

### Pattern 2: Early Return with Unlock

```cpp
if (xSemaphoreTake(mutex, timeout)) {
  if (errorCondition) {
    xSemaphoreGive(mutex);  // Don't forget!
    return;
  }
  // More operations
  xSemaphoreGive(mutex);
}
```

**Use when**: Multiple exit points in critical section

### Pattern 3: Resource Sharing

```cpp
// Shared resource
struct {
  int value;
  SemaphoreHandle_t mutex;
} sharedData;

// Access pattern
if (xSemaphoreTake(sharedData.mutex, portMAX_DELAY)) {
  sharedData.value++;  // Safe modification
  xSemaphoreGive(sharedData.mutex);
}
```

**Use when**: Multiple tasks modify shared data

## Common Pitfalls and Solutions

### Pitfall 1: Forgetting to Release Mutex

```cpp
// ❌ WRONG
if (xSemaphoreTake(mutex, timeout)) {
  doSomething();
  if (error) return;  // MUTEX LEAKED!
  xSemaphoreGive(mutex);
}
```

```cpp
// ✅ CORRECT
if (xSemaphoreTake(mutex, timeout)) {
  doSomething();
  if (error) {
    xSemaphoreGive(mutex);  // Always release
    return;
  }
  xSemaphoreGive(mutex);
}
```

### Pitfall 2: Calling Blocking Functions Inside Critical Section

```cpp
// ❌ PROBLEMATIC
if (xSemaphoreTake(mutex, timeout)) {
  Serial.println("Message");
  vTaskDelay(1000);  // Holds mutex unnecessarily long
  xSemaphoreGive(mutex);
}
```

**Better approach**: Minimize time holding the mutex
```cpp
// ✅ BETTER
if (xSemaphoreTake(mutex, timeout)) {
  // Quick operation only
  Serial.println("Message");
  xSemaphoreGive(mutex);
}
vTaskDelay(1000);  // Outside critical section
```

**Note**: In this tutorial, we deliberately delay inside the critical section to demonstrate that the mutex prevents interleaving even during delays.

### Pitfall 3: Deadlock with Multiple Mutexes

```cpp
// ❌ CAN DEADLOCK
// Task A:
xSemaphoreTake(mutex1, portMAX_DELAY);
xSemaphoreTake(mutex2, portMAX_DELAY);  // Waits for Task B

// Task B:
xSemaphoreTake(mutex2, portMAX_DELAY);
xSemaphoreTake(mutex1, portMAX_DELAY);  // Waits for Task A
```

```cpp
// ✅ CORRECT - Always acquire in same order
// Both tasks:
xSemaphoreTake(mutex1, portMAX_DELAY);
xSemaphoreTake(mutex2, portMAX_DELAY);
```

### Pitfall 4: Using Mutex from ISR

```cpp
// ❌ NEVER DO THIS
void IRAM_ATTR myISR() {
  xSemaphoreTake(mutex, 0);  // FORBIDDEN IN ISR!
}
```

**Solution**: Use binary semaphores with `xSemaphoreTakeFromISR()` for ISR contexts

## Advanced Topics

### Recursive Mutexes

Standard mutexes cannot be taken multiple times by the same task. For recursive locking:

```cpp
SemaphoreHandle_t recursiveMutex = xSemaphoreCreateRecursiveMutex();

// Same task can take multiple times
xSemaphoreTakeRecursive(recursiveMutex, portMAX_DELAY);
  xSemaphoreTakeRecursive(recursiveMutex, portMAX_DELAY);
    // Critical section
  xSemaphoreGiveRecursive(recursiveMutex);
xSemaphoreGiveRecursive(recursiveMutex);
```

### Mutex vs. Binary Semaphore vs. Counting Semaphore

| Feature | Mutex | Binary Semaphore | Counting Semaphore |
|---------|-------|------------------|-------------------|
| Priority Inheritance | ✅ Yes | ❌ No | ❌ No |
| Can be taken recursively | ✅ (if recursive) | ❌ No | ❌ No |
| Can be given by different task | ❌ No | ✅ Yes | ✅ Yes |
| Use case | Resource protection | Task synchronization | Resource counting |
| Initial count | 1 (unlocked) | 0 or 1 | N (configurable) |

### Static vs. Dynamic Allocation

**Dynamic (used in this code):**
```cpp
serialMutex = xSemaphoreCreateMutex();  // Uses heap
```

**Static (deterministic memory):**
```cpp
StaticSemaphore_t mutexBuffer;
serialMutex = xSemaphoreCreateMutexStatic(&mutexBuffer);
```

Static allocation is preferred in safety-critical systems where dynamic memory allocation is prohibited.

### Measuring Mutex Contention

```cpp
uint32_t startTime, waitTime;

startTime = millis();
if (xSemaphoreTake(mutex, timeout)) {
  waitTime = millis() - startTime;
  if (waitTime > 100) {
    Serial.printf("High contention: waited %lu ms\n", waitTime);
  }
  // Critical section
  xSemaphoreGive(mutex);
}
```

## Troubleshooting

### Mutex Creation Fails
- **Symptom**: System halts with "Failed to create mutex!"
- **Cause**: Insufficient heap memory
- **Solution**: Reduce task stack sizes or check available heap with `ESP.getFreeHeap()`

### Messages Still Interleaved
- **Symptom**: Output shows mixed messages
- **Cause**: Mutex not properly acquired or released
- **Solution**: Verify `xSemaphoreTake()` returns `pdTRUE` and `xSemaphoreGive()` is always called

### Task Appears Frozen
- **Symptom**: One task stops producing output
- **Cause**: Waiting for mutex with long timeout, or mutex never released
- **Solution**: Add debug prints before/after mutex operations to trace execution

### System Becomes Unresponsive
- **Symptom**: No output, watchdog resets
- **Cause**: Deadlock or priority inversion issue (rare with mutexes)
- **Solution**: Check mutex give/take balance, ensure no nested mutexes

### Longer Than Expected Delays
- **Symptom**: Task runs less frequently than expected
- **Cause**: Blocked waiting for mutex longer than anticipated
- **Solution**: Monitor mutex contention, consider shorter critical sections

## Real-World Applications

### 1. Sensor Data Collection

```cpp
struct SensorData {
  float temperature;
  float humidity;
  SemaphoreHandle_t mutex;
} sensors;

void ReadSensorTask(void* pv) {
  for (;;) {
    float temp = readTemperature();
    if (xSemaphoreTake(sensors.mutex, portMAX_DELAY)) {
      sensors.temperature = temp;
      xSemaphoreGive(sensors.mutex);
    }
    vTaskDelay(1000);
  }
}

void DisplayTask(void* pv) {
  for (;;) {
    if (xSemaphoreTake(sensors.mutex, portMAX_DELAY)) {
      Serial.printf("Temp: %.1f°C\n", sensors.temperature);
      xSemaphoreGive(sensors.mutex);
    }
    vTaskDelay(5000);
  }
}
```

### 2. Serial Command Processing

```cpp
SemaphoreHandle_t serialMutex;

void WiFiTask(void* pv) {
  if (xSemaphoreTake(serialMutex, 100)) {
    Serial.println("[WiFi] Connected to network");
    xSemaphoreGive(serialMutex);
  }
}

void SensorTask(void* pv) {
  if (xSemaphoreTake(serialMutex, 100)) {
    Serial.printf("[Sensor] Temperature: %.1f\n", temp);
    xSemaphoreGive(serialMutex);
  }
}
```

### 3. Shared Hardware Resource (SPI, I2C)

```cpp
SemaphoreHandle_t i2cMutex;

void ReadAccelerometer(void* pv) {
  if (xSemaphoreTake(i2cMutex, portMAX_DELAY)) {
    Wire.beginTransmission(ACCEL_ADDR);
    // ... I2C communication
    xSemaphoreGive(i2cMutex);
  }
}

void ReadGyroscope(void* pv) {
  if (xSemaphoreTake(i2cMutex, portMAX_DELAY)) {
    Wire.beginTransmission(GYRO_ADDR);
    // ... I2C communication
    xSemaphoreGive(i2cMutex);
  }
}
```

## Exercises and Experiments

### Exercise 1: Add a Third Task

Add a Task3 with priority 3 that also logs to serial:

```cpp
void Task3(void* parameter) {
  for (;;) {
    if (xSemaphoreTake(serialMutex, MUTEX_TIMEOUT)) {
      Serial.println("Task3: Highest priority task running");
      xSemaphoreGive(serialMutex);
    }
    vTaskDelay(2000 / portTICK_PERIOD_MS);
  }
}
```

**Question**: How does Task3 affect the execution of Task1 and Task2?

### Exercise 2: Measure Wait Time

Modify the code to track how long each task waits for the mutex:

```cpp
TickType_t start = xTaskGetTickCount();
if (xSemaphoreTake(serialMutex, MUTEX_TIMEOUT)) {
  TickType_t waited = xTaskGetTickCount() - start;
  Serial.printf("Task1: Waited %lu ms\n", waited * portTICK_PERIOD_MS);
  // ... rest of critical section
  xSemaphoreGive(serialMutex);
}
```

### Exercise 3: Test Timeout Behavior

Change timeout to a short value and observe:

```cpp
#define MUTEX_TIMEOUT 100  // Only 100ms timeout
```

**Question**: Do some tasks skip their logging operations? Why?

### Exercise 4: Remove Delays from Critical Section

Move the delays outside the critical section:

```cpp
if (xSemaphoreTake(serialMutex, MUTEX_TIMEOUT)) {
  Serial.println("Task1: Logging from Task 1");
  Serial.println("Task1: End of log from Task 1");
  xSemaphoreGive(serialMutex);
}
vTaskDelay(1000 / portTICK_PERIOD_MS);  // Outside
```

**Question**: How does this affect mutex contention and task responsiveness?

### Exercise 5: Implement Without Mutex

Comment out the mutex operations to see the original race condition:

```cpp
// if (xSemaphoreTake(serialMutex, MUTEX_TIMEOUT)) {
  Serial.println("Task1: Logging from Task 1");
  vTaskDelay(1000 / portTICK_PERIOD_MS);
  Serial.println("Task1: End of log from Task 1");
//   xSemaphoreGive(serialMutex);
// }
```

**Question**: How does the output differ? Is it consistent between runs?

## Best Practices Summary

✅ **DO:**
- Always check if `xSemaphoreTake()` succeeded before accessing the resource
- Always call `xSemaphoreGive()` after taking, even on error paths
- Use mutexes (not binary semaphores) for resource protection to get priority inheritance
- Keep critical sections as short as possible
- Use timeouts to prevent indefinite blocking
- Verify mutex creation succeeded before using it
- Take and give mutexes in the same function when possible

❌ **DON'T:**
- Call mutex functions from ISRs (use `FromISR` variants with binary semaphores instead)
- Hold a mutex while calling blocking functions (unless necessary)
- Forget to release a mutex on error paths
- Take multiple mutexes in different orders (can cause deadlock)
- Assume operations are atomic without protection
- Use mutexes for task synchronization (use semaphores instead)

## Conclusion

This tutorial demonstrates professional concurrent programming with FreeRTOS mutexes. The mutex ensures that critical sections execute atomically, preventing race conditions and data corruption.

**Key Takeaways:**
- **Mutexes** provide mutual exclusion for shared resources
- **Priority inheritance** prevents priority inversion automatically
- **Timeout mechanisms** prevent indefinite blocking
- **Proper synchronization** is essential for reliable multitasking systems
- Even high-priority tasks must wait for mutex holders

The difference between protected and unprotected code:
- **Without mutex**: Unpredictable, interleaved output (race condition)
- **With mutex**: Clean, atomic operations (safe concurrency)

Understanding mutexes is fundamental to building robust embedded systems, from simple sensor projects to complex industrial automation and robotics applications.

---

**Author**: Ibrahim Khadraoui & Claude Sonnet 4.5  
**Platform**: ESP32 with PlatformIO  
**Framework**: Arduino + FreeRTOS  
**Purpose**: Educational - Mutex Synchronization Demonstration  
**License**: Open Source
