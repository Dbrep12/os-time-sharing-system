/*
 * test_timer.c - checks the timer module on its own (T08).
 *
 * The handler only counts ticks. main() busy-waits on the clock and
 * checks that the count grows at the expected rate, then stops.
 * Includes sched_internal.h because the timer is not a public function.
 */
#include <signal.h>
#include <stdio.h>
#include <time.h>

#include "sched_internal.h"

static volatile sig_atomic_t ticks = 0;
static int failures = 0;

static void count_tick(int sig)
{
    (void)sig;
    ticks++;
}

static long now_ms(void)
{
    struct timespec ts;

    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec * 1000L + ts.tv_nsec / 1000000L;
}

/* Not sleep(): SIGALRM would cut it short. */
static void busy_wait_ms(long ms)
{
    long end = now_ms() + ms;

    while (now_ms() < end) { }
}

static void check(int ok, const char *what)
{
    printf("%s: %s\n", ok ? "ok" : "FAIL", what);
    if (!ok)
        failures++;
}

int main(void)
{
    int before;

    check(timer_install_handler(NULL) == -1, "NULL handler is rejected");
    check(timer_start(0) == -1, "zero quantum is rejected");
    check(timer_start(-5) == -1, "negative quantum is rejected");
    check(timer_install_handler(count_tick) == 0, "handler installs");

    /* 50 ms quantum: about 20 ticks a second. Wide limits, since a busy
     * machine can merge or delay ticks. */
    check(timer_start(50) == 0, "50 ms timer starts");
    for (int second = 1; second <= 3; second++) {
        before = ticks;
        busy_wait_ms(1000);
        printf("second %d: %d ticks\n", second, (int)ticks - before);
        check(ticks - before >= 10 && ticks - before <= 22,
              "about 20 ticks per second");
    }

    timer_stop();
    before = ticks;
    busy_wait_ms(300);
    check(ticks == before, "no ticks after timer_stop");

    /* Over one second: checks the split into seconds + microseconds. */
    ticks = 0;
    check(timer_start(1200) == 0, "1200 ms timer starts");
    busy_wait_ms(1000);
    check(ticks == 0, "no tick before 1200 ms");
    busy_wait_ms(700);
    check(ticks == 1, "one tick after 1200 ms");
    timer_stop();

    printf("%s\n", failures ? "FAILED" : "all timer tests passed");
    return failures != 0;
}
