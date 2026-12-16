# 03-threads-msgq

Multi-threaded LED mode controller built with Zephyr RTOS on STM32 Nucleo. Demonstrates interrupt-driven input with workqueue debouncing, inter-thread communication via `k_msgq`, dynamic receive timeouts, and `k_mutex`-protected shared state.

## Architecture

```text
Button ISR (active edge)
   │
   ▼
k_work_delayable (50 ms debounce)
   │  struct app_event { type, timestamp_ms }
   ▼
k_msgq (app_msgq)
   │
   ▼
led_thread (prio 5) ──► GPIO LED (dynamic timeout: K_FOREVER / K_MSEC)
   │
   ▼  (write under stats_mutex)
shared_stats { mode, timestamp_ms, press_count }
   ▲
   │  (snapshot copy under stats_mutex)
monitor_thread (prio 6) ──► Zephyr Logging (every 2000 ms)
```

## Features

* **Debounced button input:** Active-edge GPIO interrupt (`sw0`) reschedules a 50 ms delayable work item, which verifies the pin state and posts a timestamped event to `app_msgq`.
* **Event-driven LED state machine:** Single `led_thread` cycles through four modes on each press using `k_msgq_get()` with a mode-dependent timeout (`-EAGAIN` toggles the LED without extra timers or threads):
  * `LED_OFF` — solid off (`K_FOREVER`)
  * `LED_ON` — solid on (`K_FOREVER`)
  * `LED_SLOW` — 500 ms half-period (`1 Hz`)
  * `LED_FAST` — 50 ms half-period (`10 Hz`)
* **Thread-safe status monitoring:** `monitor_thread` wakes every 2000 ms, copies `shared_stats` into a local stack snapshot under `stats_mutex`, releases the lock immediately, and logs the current mode, last event timestamp, and total press count.

## Build & Flash

Tested with Zephyr RTOS using Devicetree aliases `led0` and `sw0`.

```bash
west build -b nucleo_l476rg
west flash
```

## Example Serial Output

```text
[00:00:02.000,000] <inf> app: Current State: LED_OFF @ 0 ms, #0
[00:00:03.412,000] <inf> app: Button pressed, switching to mode: LED_ON
[00:00:04.000,000] <inf> app: Current State: LED_ON @ 3412 ms, #1
[00:00:05.180,000] <inf> app: Button pressed, switching to mode: LED_SLOW
[00:00:06.000,000] <inf> app: Current State: LED_SLOW @ 5180 ms, #2
```

## Hardware Verification

Captured with a logic analyzer (Saleae Logic 2) on `PA5` (`LED`) and `PC13` (`BTN`). The trace verifies the 50 ms debounce delay (`k_work_delayable`) and full mode cycling (`LED_FAST` → `LED_OFF` → `LED_ON` → `LED_SLOW` → `LED_FAST` → `LED_OFF`).

![Logic analyzer capture showing 50 ms debounce and LED mode transitions](## Hardware Verification

Captured with a logic analyzer (Saleae Logic 2) on `PA5` (`LED`) and `PC13` (`BTN`). The trace verifies the 50 ms debounce delay (`k_work_delayable`) and full mode cycling (`LED_FAST` → `LED_OFF` → `LED_ON` → `LED_SLOW` → `LED_FAST` → `LED_OFF`).

![Logic analyzer capture showing 50 ms debounce and LED mode transitions](docs/logic-capture.png)
)
