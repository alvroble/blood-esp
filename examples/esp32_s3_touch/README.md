# Finger painting on an ESP32-S3 board

The app of [`examples/esp32_p4_touch`](../esp32_p4_touch), for Waveshare's ESP32-S3-Touch-LCD-2
(240x320). The Blood code is the same files; `main/main.c` starts this board's ST7789 panel over SPI
and its CST816D touch chip instead.

The touch chip reports one finger, says that it moved only some 50 ms after it does, and smooths its
positions. The app hides part of that: it draws each stroke two steps ahead and corrects it on the next
read. It may sleep until the first touch, which then only wakes it.

## Build it

Build the compiler and its standard library, and set `BLOOD`, `BLOOD_STD_STORE` and `BLOOD_CC`, as in
[`examples/esp_idf`](../esp_idf). Then, with ESP-IDF 5.5 loaded:

```sh
cd examples/esp32_s3_touch
idf.py -p PORT flash monitor
```

The first build downloads the touch driver. The log says `BLOOD OK` once the first picture is on the
screen.
