// Calls three Blood functions and prints each result beside the value C computes for it.
#include <inttypes.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "esp_chip_info.h"
#include "espdemo.h"
#include "sdkconfig.h"

static uint32_t c_gcd(uint32_t a, uint32_t b)
{
    while (b != 0) {
        uint32_t t = a % b;
        a = b;
        b = t;
    }
    return a;
}

static uint64_t c_checksum(const uint8_t *data, size_t len)
{
    uint64_t h = 14695981039346656037u;
    for (size_t i = 0; i < len; i++) {
        h = (h ^ data[i]) * 1099511628211u;
    }
    return h;
}

void app_main(void)
{
    esp_chip_info_t chip;
    esp_chip_info(&chip);
    printf("%s revision v%d.%d\n", CONFIG_IDF_TARGET, chip.revision / 100, chip.revision % 100);

    bool ok = true;

    uint32_t gcd = blood_gcd(1071, 462);
    ok &= gcd == c_gcd(1071, 462);
    printf("blood_gcd(1071, 462) = %" PRIu32 " (C: %" PRIu32 ")\n", gcd, c_gcd(1071, 462));

    const char *text = "Hello from C";
    uint64_t sum = blood_checksum((const uint8_t *)text, strlen(text));
    uint64_t want = c_checksum((const uint8_t *)text, strlen(text));
    ok &= sum == want;
    printf("blood_checksum(\"%s\") = %016" PRIx64 " (C: %016" PRIx64 ")\n", text, sum, want);

    // Printed in thousandths because QEMU's ESP32-P4 can panic when newlib's `%f` reads the FPU
    // rounding mode; the same happens without any Blood code.
    float zero = blood_lerp(-1.5f, 4.5f, 0.25f);
    float most = blood_lerp(10.0f, 20.0f, 0.75f);
    ok &= zero == 0.0f && most == 17.5f;
    printf("blood_lerp(-1.5, 4.5, 0.25) = %d/1000 (C: 0/1000)\n", (int)(zero * 1000.0f));
    printf("blood_lerp(10, 20, 0.75) = %d/1000 (C: 17500/1000)\n", (int)(most * 1000.0f));

    printf("BLOOD %s\n", ok ? "OK" : "FAIL");
}
