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
