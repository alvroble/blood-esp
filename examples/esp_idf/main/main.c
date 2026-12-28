// Calls Blood functions and compares each result with the value C computes or expects.
#include <inttypes.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "esp_chip_info.h"
#include "esp_heap_caps.h"
#include "espdemo.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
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

static bool check(const char *what, bool ok)
{
    printf("%-34s %s\n", what, ok ? "ok" : "FAIL");
    return ok;
}

#define BYTES(text) (const uint8_t *)(text), strlen(text)

static bool greets(const char *name, const char *want)
{
    char out[64];
    uint32_t n = blood_greet(BYTES(name), (uint8_t *)out, sizeof out);
    return n == strlen(want) && n <= sizeof out && memcmp(out, want, n) == 0;
}

// A trap refuses one call: Blood returns zero, records why, and the program goes on.
static bool refused(const char *what, uint32_t result)
{
    int32_t code = blood_last_trap_code();
    printf("  refused, code %" PRId32 ": %s\n", code, blood_last_trap_msg());
    return check(what, code != 0 && result == 0) && blood_gcd(1071, 462) == 21 && blood_last_trap_code() == 0;
}

static bool text_heap_and_errors(void)
{
    bool ok = check("text", greets("Ana", "Hola, Ana: 3 bytes"));
    ok &= check("text that is not ASCII", greets("Íñigo", "Hola, Íñigo: 7 bytes"));
    ok &= check("lists on the heap", blood_prime_sum(1000) == 76127);
    ok &= check("handled errors", blood_parse(BYTES("2026")) == 2026 && blood_parse(NULL, 0) == -1
                                      && blood_parse(BYTES("12x")) == -4 && blood_last_trap_code() == 0);
    const uint8_t three[3] = { 7, 8, 9 };
    ok &= check("in bounds", blood_at(three, 3, 2) == 9);
    ok &= refused("out of bounds", blood_at(three, 3, 3));
    ok &= refused("overflow", (uint32_t)blood_parse(BYTES("99999999999")));
    ok &= check("a list", blood_pick(100, 99) == 297);
    ok &= refused("past the end of a list", blood_pick(100, 100));
    ok &= refused("out of memory", blood_reserve(1u << 30));
    return ok;
}

typedef struct {
    SemaphoreHandle_t done;
    int seed;
    bool ok;
} job_t;

// Each task has its own Blood state, so a trap in one does not touch the other.
static void blood_task(void *arg)
{
    job_t *job = arg;
    const uint8_t three[3] = { 7, 8, 9 };
    char name[16], want[48];
    job->ok = true;
    for (int i = 0; i < 200; i++) {
        snprintf(name, sizeof name, "task %d.%d", job->seed, i);
        snprintf(want, sizeof want, "Hola, %s: %d bytes", name, (int)strlen(name));
        job->ok &= greets(name, want) && blood_prime_sum(100) == 1060;
        if (i % 2 == job->seed) {
            job->ok &= blood_at(three, 3, 5) == 0 && blood_last_trap_code() != 0;
        }
        taskYIELD();
        job->ok &= (blood_last_trap_code() != 0) == (i % 2 == job->seed);
    }
    xSemaphoreGive(job->done);
    vTaskDelete(NULL);
}

static bool two_tasks(void)
{
    job_t jobs[2];
    for (int i = 0; i < 2; i++) {
        jobs[i] = (job_t) { .done = xSemaphoreCreateBinary(), .seed = i };
        xTaskCreate(blood_task, "blood", 8192, &jobs[i], 5, NULL);
    }
    bool ok = true;
    for (int i = 0; i < 2; i++) {
        xSemaphoreTake(jobs[i].done, portMAX_DELAY);
        ok &= jobs[i].ok;
        vSemaphoreDelete(jobs[i].done);
    }
    vTaskDelay(pdMS_TO_TICKS(50)); // The idle task frees what the two tasks held.
    return ok;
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

    ok &= text_heap_and_errors();
    ok &= check("two tasks", two_tasks());

    // Everything above has run once, so running it again must leave the heap as it was.
    size_t before = heap_caps_get_free_size(MALLOC_CAP_DEFAULT);
    for (int i = 0; i < 100; i++) {
        ok &= greets("Ana", "Hola, Ana: 3 bytes") && blood_prime_sum(1000) == 76127;
        ok &= blood_reserve(1u << 30) == 0 && blood_pick(100, 100) == 0;
    }
    for (int i = 0; i < 5; i++) {
        ok &= two_tasks();
    }
    size_t after = heap_caps_get_free_size(MALLOC_CAP_DEFAULT);
    printf("free heap: %u before, %u after\n", (unsigned)before, (unsigned)after);
    ok &= check("no leaks", after >= before);
    printf("stack left in app_main: %u bytes\n", (unsigned)uxTaskGetStackHighWaterMark(NULL));

    printf("BLOOD %s\n", ok ? "OK" : "FAIL");
}
