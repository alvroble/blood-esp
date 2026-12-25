# Blood's tasks on FreeRTOS

`scope`, `fork`, `join`, `Mutex`, `Channel`, `with_timeout` and `par_map` on ESP32-C3, ESP32-P4 and
ESP32-S3, with C checking each answer, that no memory is lost, and how much the second core adds.

Each `fork` runs on a FreeRTOS task that Blood starts, keeps for the next `fork` and ends after a
second without work. There are at most 8, with 12 KB of stack each, on any core and at the priority
of the task that forks. C may change that at any time, for the tasks that start from then on:

```c
blood_tasks_config(4, 16384, 5, 1);   // at most 4, 16 KB of stack, priority 5, on core 1
blood_tasks_config(0, 0, 0, -1);      // same number and stack, the caller's priority, any core
```

A `fork` over the limit waits its turn, so tasks that run for good need one place each. `fork`,
locks and channels may block: do not use them in an interrupt.

## Two cores

`par_map` over two cores, against one core alone, on real boards:

| Board | Times as fast |
| --- | --- |
| ESP32-P4 at 360 MHz | 1.93 |
| ESP32-S3 at 160 MHz, 16 KB instruction cache (the default) | 1.32 |
| ESP32-S3 at 160 MHz, 32 KB instruction cache | 1.65 |

The ESP32-S3's cores slow each other down even in a C loop that touches no data, which gains 1.19
times with the default cache. `CONFIG_ESP32S3_INSTRUCTION_CACHE_32KB=y` costs 16 KB of internal RAM.

## Build it

Build the compiler and its standard library, and set `BLOOD`, `BLOOD_STD_STORE` and `BLOOD_CC`, as in
[`examples/esp_idf`](../esp_idf). Then, with ESP-IDF 5.5 loaded:

```sh
cd examples/esp32_tasks
idf.py set-target esp32s3   # or esp32p4, esp32c3
idf.py -p PORT flash monitor
```

The app ends with `BLOOD OK`.
