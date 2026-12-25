// Runs Blood's tasks on FreeRTOS three times over, then measures what the second core adds.
#include <stdio.h>
#include "esp_heap_caps.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "taskdemo.h"

#define TRAP_BOUNDS_CHECK 4
// Under two seconds of work on one ESP32-S3 core at 160 MHz. Over five without a pause sets off the
// task watchdog.
#define ROWS 160

static int wrong;

static void check(const char *what, uint32_t got, uint32_t want, int32_t want_trap)
{
    int32_t trap = blood_last_trap_code();
    bool ok = got == want && trap == want_trap;
    if (!ok) wrong++;
    printf("%-10s %s (%lu, trap %ld)\n", what, ok ? "ok" : "WRONG", (unsigned long)got, (long)trap);
}

static int64_t timed(uint32_t (*work)(uint32_t), uint32_t rows, uint32_t *sum)
{
    int64_t start = esp_timer_get_time();
    *sum = work(rows);
    return esp_timer_get_time() - start;
}

void app_main(void)
{
    size_t before = 0;
    for (int round = 1; round <= 3; round++) {
        check("fork", tasks_fork(500), 0, 0);
        check("channel", tasks_channel(200), 0, 0);
        check("mutex", tasks_mutex(1000), 0, 0);
        check("error", tasks_error(), 0, 0);
        check("timeout", tasks_timeout(), 0, 0);
        check("list", tasks_trap(5), 6, 0);
        // An idle Blood task ends after a second and gives its memory back.
        vTaskDelay(pdMS_TO_TICKS(1500));
        size_t now = heap_caps_get_free_size(MALLOC_CAP_8BIT);
        printf("round %d: %u FreeRTOS tasks, %u bytes free\n", round, (unsigned)uxTaskGetNumberOfTasks(), (unsigned)now);
        if (round > 1 && now != before) {
            printf("memory    WRONG (%d bytes lost)\n", (int)before - (int)now);
            wrong++;
        }
        before = now;
    }
    check("trap", tasks_trap(1000), 0, TRAP_BOUNDS_CHECK);
    check("after trap", tasks_channel(200), 0, 0);

    uint32_t one, all;
    int64_t alone = timed(tasks_serial, ROWS, &one);
    int64_t shared = timed(tasks_par_map, ROWS, &all);
    check("par_map", all, one, 0);
    printf("%lu core(s): %lld ms alone, %lld ms shared, %.2f times as fast\n", (unsigned long)tasks_width(),
           alone / 1000, shared / 1000, (double)alone / shared);
    printf(wrong ? "BLOOD FAILED: %d wrong\n" : "BLOOD OK\n", wrong);
}
