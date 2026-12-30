/* Round-robin scheduler loop and task switching (T14, T15). */
#include <stddef.h>

#include "sched_internal.h"

ucontext_t sched_context;
task_t    *current_task = NULL;

int sched_init(int quantum_ms)
{
    if (quantum_ms <= 0)
        return -1;

    current_task = NULL;
    return 0;
}

void sched_run(void)
{
    /* Keep SIGALRM blocked while the scheduler manipulates the ready queue. */
    block_alarm();

    while (!queue_is_empty()) {
        task_t *next = queue_dequeue();
        current_task = next;
        next->state  = TASK_RUNNING;

        /*
         * Switching into next installs next->context.uc_sigmask (which
         * task_entry unblocks), and returning here restores sched_context's
         * blocked mask.
         */
        if (swapcontext(&sched_context, &next->context) == -1) {
            /* Keep the task valid and queued if the context switch fails.
             * Leave the loop rather than repeatedly retrying a bad context.
             */
            current_task = NULL;
            next->state = TASK_READY;
            queue_enqueue(next);
            break;
        }
        current_task = NULL;

        if (next->state == TASK_DONE) {
            task_destroy(next);
        } else {
            next->state = TASK_READY;
            queue_enqueue(next);
        }
    }

    unblock_alarm();
}

int task_current_id(void)
{
    return current_task != NULL ? current_task->id : -1;
}

void task_yield(void)
{
    if (current_task == NULL)
        return;

    /* Block SIGALRM across the switch so a tick cannot interrupt mid-yield. */
    block_alarm();
    swapcontext(&current_task->context, &sched_context);
    unblock_alarm();
}