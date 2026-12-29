/*
 * signals.c - turn delivery of SIGALRM off and back on (T09).
 *
 * Put block_alarm() / unblock_alarm() around code that a tick must not
 * interrupt halfway, such as changes to the ready queue.
 *
 * Calls do not nest: one unblock_alarm() turns delivery back on however
 * many times block_alarm() was called before it.
 */
#include <signal.h>
#include <stddef.h>

#include "sched_internal.h"

/* how is SIG_BLOCK or SIG_UNBLOCK. Only SIGALRM is touched, so Ctrl+C
 * keeps working. */
static void change_alarm_mask(int how)
{
    sigset_t set;

    sigemptyset(&set);
    sigaddset(&set, SIGALRM);
    sigprocmask(how, &set, NULL);
}

void block_alarm(void)
{
    change_alarm_mask(SIG_BLOCK);
}

void unblock_alarm(void)
{
    change_alarm_mask(SIG_UNBLOCK);
}
