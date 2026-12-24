# Blood functions in an ESP-IDF app

`main/main.c` calls three functions from `blood/main.blood` and prints each result beside the one C
computes. ESP-IDF owns startup, FreeRTOS and the drivers; Blood adds one static archive and a header.

You need ESP-IDF 5.5, its `esp-clang` tool, and a `blood` built from this checkout:

```sh
export BLOOD=/path/to/blood
export BLOOD_CC=/path/to/esp-clang/bin/clang
idf.py set-target esp32p4   # or esp32c3
idf.py build
```

ESP32-P4 chips before revision 3.0 need `CONFIG_ESP32P4_SELECTS_REV_LESS_V3=y`; ESP-IDF builds for
3.1 and later by default, and one image does not run on both.

The app ends with `BLOOD OK` when every result matches.
