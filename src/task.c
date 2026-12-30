/* Task creation and cleanup: each task has its own stack and saved context. */
#include <signal.h>
#include <stdlib.h>

#include "sched_internal.h"

/* Next id to hand out; only changed with SIGALRM blocked. */
static int next_id = 1;

/* First code a task runs; no args because makecontext only passes ints. */
static void task_entry(void)
{
    unblock_alarm(); /* started with SIGALRM blocked; allow preemption */

    task_t *self = current_task;
    self->fn(self->arg);

    block_alarm(); /* block first so no tick lands between DONE and leaving */
    self->state = TASK_DONE;
    setcontext(&sched_context); /* scheduler frees us */

    /* Only reached if setcontext failed, uc_link takes over. */
}

task_t *task_create(task_fn fn, void *arg)
{
    if (fn == NULL)
        return NULL;

    task_t *t = malloc(sizeof *t);
    if (t == NULL)
        return NULL;

    t->stack = malloc(SCHED_STACK_SIZE);
    if (t->stack == NULL) {
        free(t);
        return NULL;
    }

    /* makecontext needs a context getcontext already filled in. */
    if (getcontext(&t->context) == -1) {
        free(t->stack);
        free(t);
        return NULL;
    }

    t->context.uc_stack.ss_sp    = t->stack;
    t->context.uc_stack.ss_size  = SCHED_STACK_SIZE;
    t->context.uc_stack.ss_flags = 0;
    t->context.uc_link           = &sched_context; /* fallback exit */

    /* The switch installs this mask, so no tick can land mid-switch. */
    sigaddset(&t->context.uc_sigmask, SIGALRM);

    makecontext(&t->context, task_entry, 0);

    t->fn  = fn;
    t->arg = arg;

    /* Publish the task atomically with respect to the timer. The scheduler
     * must never observe a partially initialized TCB or a half-updated queue.
     */
    block_alarm();
    t->id    = next_id++;
    t->state = TASK_READY;
    t->next  = NULL;
    queue_enqueue(t);
    unblock_alarm();

    return t;
}

/* Free a DONE task's stack, then struct. The scheduler calls this only while
 * SIGALRM is already blocked and after the task has left the ready queue.
 * Do not add a nested block/unblock pair here: unblock_alarm() would reopen
 * SIGALRM before the scheduler has finished its critical section.
 */
void task_destroy(task_t *t)
{
    if (t == NULL)
        return;
    free(t->stack);
    free(t);
}