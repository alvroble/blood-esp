idf_component_register(SRCS "main.c"
    REQUIRES esp_lcd_touch_cst816s esp_lcd esp_driver_gpio esp_driver_i2c esp_driver_spi)

# Blood compiles its package to one static archive and a C header for the chip in use. `BLOOD`
# names the compiler, and `BLOOD_CC` (Espressif's clang; `examples/esp_idf/README.md` says which) is read
# by the compiler itself.
# The app is the one of the ESP32-P4 example.
set(blood_dir "${CMAKE_CURRENT_SOURCE_DIR}/../../esp32_p4_touch/blood")
set(blood_out "${CMAKE_CURRENT_BINARY_DIR}/blood")
if(DEFINED ENV{BLOOD})
    set(blood_exe "$ENV{BLOOD}")
else()
    find_program(blood_exe blood REQUIRED)
endif()
file(GLOB blood_sources CONFIGURE_DEPENDS "${blood_dir}/*.blood")
file(MAKE_DIRECTORY "${blood_out}")
add_custom_command(
    OUTPUT "${blood_out}/libpaint.a" "${blood_out}/paint.h"
    COMMAND "${blood_exe}" build . --emit staticlib --target ${IDF_TARGET}
            -o "${blood_out}/libpaint.a" --emit-header "${blood_out}/paint.h"
    WORKING_DIRECTORY "${blood_dir}"
    DEPENDS ${blood_sources} "${blood_exe}"
    VERBATIM)
add_custom_target(blood_paint DEPENDS "${blood_out}/libpaint.a" "${blood_out}/paint.h")
add_dependencies(${COMPONENT_LIB} blood_paint)
# Blood recovers from a trap with `longjmp`, which `esp_rom` replaces on Xtensa chips.
add_prebuilt_library(paint "${blood_out}/libpaint.a" REQUIRES esp_rom)
target_link_libraries(${COMPONENT_LIB} PRIVATE paint)
target_include_directories(${COMPONENT_LIB} PRIVATE "${blood_out}")
