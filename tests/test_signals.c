/*
 * test_signals.c - checks block_alarm / unblock_alarm on their own (T09).
 *
 * Starts a fast 10 ms timer directly with setitimer(), so this test does
 * not need the timer module (T08).
 * Includes sched_internal.h because these are not public functions.
 */
#include <signal.h>
#include <stdio.h>
#include <sys/time.h>
#include <time.h>

#include "sched_internal.h"

static volatile sig_atomic_t ticks = 0;
static volatile sig_atomic_t interrupts = 0;
static int failures = 0;

static void count_tick(int sig)
{
    (void)sig;
    ticks++;
}

static void count_interrupt(int sig)
{
    (void)sig;
    interrupts++;
}

static void set_handler(int sig, void (*handler)(int))
{
    struct sigaction sa = {0};

    sa.sa_handler = handler;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = SA_RESTART;
    sigaction(sig, &sa, NULL);
}

/* Fire SIGALRM every ms milliseconds (under 1000); 0 stops the timer. */
static void set_timer(int ms)
{
    struct itimerval tv = {0};

    tv.it_interval.tv_usec = ms * 1000;
    tv.it_value = tv.it_interval;
    setitimer(ITIMER_REAL, &tv, NULL);
}

static long now_ms(void)
{
    struct timespec ts;

    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec * 1000L + ts.tv_nsec / 1000000L;
}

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

    set_handler(SIGALRM, count_tick);
    set_handler(SIGINT, count_interrupt);

    set_timer(10);
    busy_wait_ms(200);
    check(ticks > 0, "ticks arrive before blocking");

    block_alarm();
    before = ticks;
    busy_wait_ms(200);
    check(ticks == before, "no ticks while blocked");

    raise(SIGINT);
    check(interrupts == 1, "Ctrl+C signal still gets through");

    /* Many ticks were due, but only one is kept waiting. Stop the timer
     * first so a new tick cannot blur the count. */
    set_timer(0);
    unblock_alarm();
    check(ticks == before + 1, "exactly one waiting tick runs on unblock");

    before = ticks;
    set_timer(10);
    busy_wait_ms(200);
    check(ticks > before, "ticks arrive again after unblocking");
    set_timer(0);

    printf("%s\n", failures ? "FAILED" : "all signal tests passed");
    return failures != 0;
}
