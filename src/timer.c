/*
 * timer.c - the scheduler's clock (T08).
 *
 * Sends SIGALRM to this process once every quantum. What happens on each
 * tick is up to the handler passed to timer_install_handler() (T16).
 */
#include <signal.h>
#include <stddef.h>
#include <sys/time.h>

#include "sched_internal.h"

int timer_install_handler(void (*handler)(int))
{
    struct sigaction sa = {0};

    if (handler == NULL)
        return -1;

    sa.sa_handler = handler;
    sigemptyset(&sa.sa_mask);
    /* Restart interrupted system calls instead of failing with EINTR. */
    sa.sa_flags = SA_RESTART;

    return sigaction(SIGALRM, &sa, NULL);
}

int timer_start(int quantum_ms)
{
    struct itimerval tv;

    /* Zero would silently disarm the timer rather than start it. */
    if (quantum_ms <= 0)
        return -1;

    /* tv_usec must stay below 1,000,000, so whole seconds go in tv_sec. */
    tv.it_interval.tv_sec  = quantum_ms / 1000;
    tv.it_interval.tv_usec = (quantum_ms % 1000) * 1000;
    tv.it_value = tv.it_interval;  /* first tick after one full quantum */

    return setitimer(ITIMER_REAL, &tv, NULL);
}

void timer_stop(void)
{
    struct itimerval off = {0};

    setitimer(ITIMER_REAL, &off, NULL);
}
