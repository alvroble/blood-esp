# Finger painting on an ESP32-P4 board

A touch-screen app for Waveshare's ESP32-P4-WIFI6-Touch-LCD-4B (720x720). `main/main.c` starts the
panel and the touch chip with Waveshare's ST7703 driver and Espressif's GT911 driver, then calls
Blood. Blood does the rest: it reads the fingers, keeps the picture and sends the changed rows to the
panel.

- `blood/main.blood` is the app. `extern service Board` names the four C functions it calls.
- `blood/canvas.blood` draws rectangles, thick lines and text into memory.
- `blood/font.blood` is the font.

Paint with up to five fingers, pick a color at the bottom, and press `CLR` to start again.

The drawing code needs no board: `blood test .` in `blood/` checks it on your computer.

## Build it

Build the compiler and its standard library, and set `BLOOD`, `BLOOD_STD_STORE` and `BLOOD_CC`, as in
[`examples/esp_idf`](../esp_idf). Then, with ESP-IDF 5.5 loaded:

```sh
cd examples/esp32_p4_touch
idf.py -p PORT flash monitor
```

The first build downloads the two drivers. `PORT` is the board's `USB TO UART` connector. The log says
`BLOOD OK` once the first picture is on the screen.

`sdkconfig.defaults` is for chips before revision 3.0. For a later chip, take out
`CONFIG_ESP32P4_SELECTS_REV_LESS_V3`.

Another panel needs another `main.c` only: `paint_run` takes any `esp_lcd` panel, any `esp_lcd_touch`
chip, the size in pixels and how many steps ahead of the finger to draw: 0, or more for a touch chip that
reports late.
