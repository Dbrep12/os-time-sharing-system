/*
 * test_task.c - tests for src/task.c (T10).
 *
 * task.c needs the ready queue (T12), the alarm masking functions (T09) and
 * the scheduler's globals (T14). Until those exist, this file defines its
 * own versions of them. The linker takes a symbol from libsched.a only if
 * nothing has defined it yet, so these keep being used after the real
 * modules are merged.
 *
 * Here the test itself plays the scheduler: it sets current_task and
 * switches into the task with swapcontext.
 */
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>

#include "sched_internal.h"

/* ---- Stubs for what task.c uses ------------------------------------------ */

ucontext_t sched_context;
task_t    *current_task;

#define MAX_QUEUED 16
static task_t *queued[MAX_QUEUED];
static int     n_queued;
static int     enqueued_unblocked; /* enqueues done with SIGALRM unblocked */

static int n_block, n_unblock;

static int alarm_is_blocked(void)
{
    sigset_t now;
    sigprocmask(SIG_BLOCK, NULL, &now);
    return sigismember(&now, SIGALRM);
}

void block_alarm(void)
{
    sigset_t s;
    sigemptyset(&s);
    sigaddset(&s, SIGALRM);
    sigprocmask(SIG_BLOCK, &s, NULL);
    n_block++;
}

void unblock_alarm(void)
{
    sigset_t s;
    sigemptyset(&s);
    sigaddset(&s, SIGALRM);
    sigprocmask(SIG_UNBLOCK, &s, NULL);
    n_unblock++;
}

void queue_enqueue(task_t *t)
{
    if (!alarm_is_blocked())
        enqueued_unblocked++;
    if (n_queued < MAX_QUEUED)
        queued[n_queued++] = t;
}

/* ---- Tiny test framework ------------------------------------------------- */

static int failures;

#define CHECK(cond)                                                     \
    do {                                                                \
        if (!(cond)) {                                                  \
            fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
            failures++;                                                 \
        }                                                               \
    } while (0)

/* ---- Task functions used by the tests ------------------------------------ */

static int       ran_with;        /* value of *arg seen by record_arg     */
static task_t   *seen_current;    /* current_task as seen inside the task */
static int       alarm_blocked_inside = -1;

static void record_arg(void *arg)
{
    ran_with             = *(int *)arg;
    seen_current         = current_task;
    alarm_blocked_inside = alarm_is_blocked();
}

static void do_nothing(void *arg)
{
    (void)arg;
}

/* Only for T10: frees a task by hand. T11 replaces this with task_destroy. */
static void free_task(task_t *t)
{
    free(t->stack);
    free(t);
}

/* ---- Tests --------------------------------------------------------------- */

/* task_create fills in every field and puts the task in the queue. */
static void test_create_fields(void)
{
    int arg = 42;
    n_queued = 0;
    enqueued_unblocked = 0;

    task_t *t = task_create(record_arg, &arg);
    CHECK(t != NULL);
    if (t == NULL)
        return;

    CHECK(t->state == TASK_READY);
    CHECK(t->fn == record_arg);
    CHECK(t->arg == &arg);
    CHECK(t->stack != NULL);
    CHECK(t->context.uc_stack.ss_sp == t->stack);
    CHECK(t->context.uc_stack.ss_size == SCHED_STACK_SIZE);
    CHECK(t->context.uc_link == &sched_context);
    CHECK(sigismember(&t->context.uc_sigmask, SIGALRM) == 1);

    CHECK(n_queued == 1 && queued[0] == t);
    CHECK(enqueued_unblocked == 0);   /* enqueued with SIGALRM blocked */
    CHECK(!alarm_is_blocked());       /* and unblocked again afterwards */

    free_task(t);
}

/* Every task gets a different id, and they are enqueued in creation order. */
static void test_unique_ids(void)
{
    enum { N = 5 };
    task_t *t[N];
    n_queued = 0;

    for (int i = 0; i < N; i++) {
        t[i] = task_create(do_nothing, NULL);
        CHECK(t[i] != NULL);
        if (t[i] == NULL)
            return;
    }
    for (int i = 0; i < N; i++) {
        CHECK(queued[i] == t[i]);
        for (int j = i + 1; j < N; j++)
            CHECK(t[i]->id != t[j]->id);
    }
    for (int i = 0; i < N; i++)
        free_task(t[i]);
}

/* Switching into a task runs fn(arg) and control comes back afterwards. */
static void test_switch_runs_fn(void)
{
    int arg = 7;
    ran_with = 0;
    seen_current = NULL;
    alarm_blocked_inside = -1;

    task_t *t = task_create(record_arg, &arg);
    CHECK(t != NULL);
    if (t == NULL)
        return;

    int unblocks_before = n_unblock;

    current_task = t;
    t->state = TASK_RUNNING;
    /* Saves "here" in sched_context; the task's uc_link brings us back. */
    CHECK(swapcontext(&sched_context, &t->context) == 0);
    current_task = NULL;

    CHECK(ran_with == 7);
    CHECK(seen_current == t);
    CHECK(alarm_blocked_inside == 0);         /* task_entry unblocked it */
    CHECK(n_unblock == unblocks_before + 1);  /* exactly once, in task_entry */
    CHECK(!alarm_is_blocked());               /* our own mask is back */

    free_task(t);
}

static void test_null_fn(void)
{
    n_queued = 0;
    CHECK(task_create(NULL, NULL) == NULL);
    CHECK(n_queued == 0);
}

int main(void)
{
    test_create_fields();
    test_unique_ids();
    test_switch_runs_fn();
    test_null_fn();

    if (failures) {
        fprintf(stderr, "test_task: %d check(s) failed\n", failures);
        return 1;
    }
    printf("test_task: all checks passed\n");
    return 0;
}
