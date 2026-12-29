/*
 * task.c - creating tasks (T10) and finishing them (T11).
 *
 * A task is a function plus everything needed to pause and resume it:
 * its own stack and a saved CPU context (ucontext_t). task_create builds
 * that context so the first switch into the task starts task_entry() on
 * the task's private stack.
 */
#include <signal.h>
#include <stdlib.h>

#include "sched_internal.h"

/* Next id to hand out. Only touched with SIGALRM blocked (see task_create). */
static int next_id = 1;

/*
 * First code every task runs, on its own stack.
 *
 * makecontext() can only pass int arguments portably, and a pointer does not
 * fit in an int on 64-bit systems. So the entry function takes no arguments
 * and finds its task through current_task, which whoever switches into the
 * task must set first.
 *
 * The task starts with SIGALRM blocked (task_create puts it in the context's
 * signal mask), so a tick cannot interrupt the switch into it. Unblocking is
 * the first thing it does; from then on the task can be preempted.
 */
static void task_entry(void)
{
    unblock_alarm();

    task_t *self = current_task;
    self->fn(self->arg);

    /*
     * fn is finished. Block SIGALRM before marking the task DONE: otherwise
     * a tick could land after the state change but before we leave, and the
     * scheduler would save a DONE task's context and could free its stack
     * while we are still running on it.
     */
    block_alarm();
    self->state = TASK_DONE;

    /*
     * Leave for good. The scheduler frees this task (task_destroy) once it
     * is back on its own stack; we cannot free the stack we are running on.
     * setcontext installs sched_context's own signal mask.
     */
    setcontext(&sched_context);

    /* Only reached if setcontext failed; uc_link then takes us there. */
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

    /*
     * getcontext fills in a valid context (including the current signal
     * mask); makecontext then only changes where it starts and on which
     * stack. makecontext on an uninitialised context is undefined.
     */
    if (getcontext(&t->context) == -1) {
        free(t->stack);
        free(t);
        return NULL;
    }

    t->context.uc_stack.ss_sp    = t->stack;
    t->context.uc_stack.ss_size  = SCHED_STACK_SIZE;
    t->context.uc_stack.ss_flags = 0;
    t->context.uc_link           = &sched_context;

    /*
     * Switching to a context also installs its signal mask. With SIGALRM
     * blocked in it, the switch into the task is not interrupted halfway;
     * task_entry unblocks it once it is running on its own stack.
     */
    sigaddset(&t->context.uc_sigmask, SIGALRM);

    makecontext(&t->context, task_entry, 0);

    t->fn    = fn;
    t->arg   = arg;
    t->state = TASK_READY;
    t->next  = NULL;

    /*
     * The queue is not signal-safe, and next_id++ is a read then a write:
     * a running task calling task_create could be preempted between them.
     * Blocking SIGALRM makes both happen as one step.
     */
    block_alarm();
    t->id = next_id++;
    queue_enqueue(t);
    unblock_alarm();

    return t;
}

/*
 * Free a finished task. Call only from the scheduler's context, after the
 * task has switched away for the last time, and never on a task that is
 * still in the ready queue. The stack goes first because the struct holds
 * the only pointer to it.
 */
void task_destroy(task_t *t)
{
    if (t == NULL)
        return;
    free(t->stack);
    free(t);
}
