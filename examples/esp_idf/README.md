# Blood functions in an ESP-IDF app

`main/main.c` calls the functions in `blood/main.blood` and checks each result. ESP-IDF owns startup,
FreeRTOS and the drivers; Blood adds one static archive and a header.

It covers numbers, text, lists on the heap, errors that Blood handles, and traps. A trap (a bad index,
an overflow, no memory left) refuses that one call: Blood returns zero, `blood_last_trap_code()` and
`blood_last_trap_msg()` say why, and the program goes on. Two FreeRTOS tasks then call Blood at once,
and the heap must end as it began.

Give a task that calls Blood 8 KB of stack, as `sdkconfig.defaults` does for `app_main`.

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
idf.py set-target esp32p4   # or esp32c3, esp32s3
idf.py build
```

ESP32-P4 chips before revision 3.0 need `CONFIG_ESP32P4_SELECTS_REV_LESS_V3=y`; ESP-IDF builds for
3.1 and later by default, and one image does not run on both.

The app ends with `BLOOD OK` when every result matches.
