# Blood functions in an ESP-IDF app

`main/main.c` calls three functions from `blood/main.blood` and prints each result beside the one C
computes. ESP-IDF owns startup, FreeRTOS and the drivers; Blood adds one static archive and a header.

## Build it

An installed `blood` does not know these targets, so build the compiler and its standard library from
this checkout first. Run this at the repository root, before you set `BLOOD_CC`:

```sh
blood build --dev blood.drive.main -o /tmp/blood-esp
/tmp/blood-esp build --std-store /tmp/std-esp   # into a folder that does not exist yet
```

A store works only with the `blood` that built it: rebuild both together. Without
`BLOOD_STD_STORE` the example fails with ``no method `.to_u64` on `u8` ``.

Then, with ESP-IDF 5.5 installed and its `export.sh` loaded:

```sh
python "$IDF_PATH/tools/idf_tools.py" install esp-clang
export BLOOD=/tmp/blood-esp
export BLOOD_STD_STORE=/tmp/std-esp
export BLOOD_CC=/path/to/esp-clang/bin/clang   # under ~/.espressif/tools/esp-clang/

cd examples/esp_idf
idf.py set-target esp32p4   # or esp32c3
idf.py build
```

ESP32-P4 chips before revision 3.0 need `CONFIG_ESP32P4_SELECTS_REV_LESS_V3=y`; ESP-IDF builds for
3.1 and later by default, and one image does not run on both.

The app ends with `BLOOD OK` when every result matches.
