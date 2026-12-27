idf_component_register(SRCS "main.c")

# Blood compiles its package to one static archive and a C header for the chip in use. `BLOOD`
# names the compiler, and `BLOOD_CC` (Espressif's clang; `examples/esp_idf/README.md` says which) is read
# by the compiler itself.
set(blood_dir "${CMAKE_CURRENT_SOURCE_DIR}/../blood")
set(blood_out "${CMAKE_CURRENT_BINARY_DIR}/blood")
if(DEFINED ENV{BLOOD})
    set(blood_exe "$ENV{BLOOD}")
else()
    find_program(blood_exe blood REQUIRED)
endif()
file(GLOB blood_sources CONFIGURE_DEPENDS "${blood_dir}/*.blood")
file(MAKE_DIRECTORY "${blood_out}")
add_custom_command(
    OUTPUT "${blood_out}/libespdemo.a" "${blood_out}/espdemo.h"
    COMMAND "${blood_exe}" build . --emit staticlib --target ${IDF_TARGET}
            -o "${blood_out}/libespdemo.a" --emit-header "${blood_out}/espdemo.h"
    WORKING_DIRECTORY "${blood_dir}"
    DEPENDS ${blood_sources} "${blood_exe}"
    VERBATIM)
add_custom_target(blood_espdemo DEPENDS "${blood_out}/libespdemo.a" "${blood_out}/espdemo.h")
add_dependencies(${COMPONENT_LIB} blood_espdemo)
# Blood recovers from a trap with `longjmp`, which `esp_rom` replaces on Xtensa chips.
add_prebuilt_library(espdemo "${blood_out}/libespdemo.a" REQUIRES esp_rom)
target_link_libraries(${COMPONENT_LIB} PRIVATE espdemo)
target_include_directories(${COMPONENT_LIB} PRIVATE "${blood_out}")
