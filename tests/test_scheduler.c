/* Tests for src/scheduler.c (T14); stubs block/unblock until T09 is merged. */
#include <signal.h>
#include <stdio.h>

#include "sched_internal.h"

void block_alarm(void)
{
    sigset_t s;
    sigemptyset(&s);
    sigaddset(&s, SIGALRM);
    sigprocmask(SIG_BLOCK, &s, NULL);
}

void unblock_alarm(void)
{
    sigset_t s;
    sigemptyset(&s);
    sigaddset(&s, SIGALRM);
    sigprocmask(SIG_UNBLOCK, &s, NULL);
}

static int failures;

#define CHECK(cond)                                                         \
    do {                                                                    \
        if (!(cond)) {                                                      \
            fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
            failures++;                                                     \
        }                                                                   \
    } while (0)

static int ran_count;
static int seen_ids[3];

static void simple_task(void *arg)
{
    int idx = *(int *)arg;
    seen_ids[idx] = task_current_id();
    ran_count++;
}

static void test_init_and_empty_run(void)
{
    CHECK(sched_init(0) == -1);
    CHECK(sched_init(-10) == -1);
    CHECK(sched_init(20) == 0);
    CHECK(task_current_id() == -1);

    /* Running with no tasks should return cleanly. */
    sched_run();
    CHECK(task_current_id() == -1);
}

static void test_run_multiple_tasks(void)
{
    int indices[3] = { 0, 1, 2 };
    ran_count = 0;

    CHECK(sched_init(20) == 0);
    for (int i = 0; i < 3; i++) {
        seen_ids[i] = -1;
        CHECK(task_create(simple_task, &indices[i]) != NULL);
    }

    sched_run();

    CHECK(ran_count == 3);
    CHECK(task_current_id() == -1);
    for (int i = 0; i < 3; i++)
        CHECK(seen_ids[i] > 0);
}

static char yield_log[16];
static int  yield_len;

static void abc_task(void *arg)
{
    char label = *(char *)arg;
    for (int i = 0; i < 2; i++) {
        printf("%c\n", label);
        if (yield_len < (int)sizeof(yield_log) - 1)
            yield_log[yield_len++] = label;
        task_yield();
    }
}

static void test_voluntary_yield_abc(void)
{
    char labels[3] = { 'A', 'B', 'C' };
    const char expected[] = "ABCABC";

    yield_len = 0;
    CHECK(sched_init(20) == 0);

    /* Yielding outside any task must be a safe no-op. */
    task_yield();

    for (int i = 0; i < 3; i++)
        CHECK(task_create(abc_task, &labels[i]) != NULL);

    sched_run();

    yield_log[yield_len] = '\0';
    CHECK(yield_len == 6);
    for (int i = 0; i < 6; i++)
        CHECK(yield_log[i] == expected[i]);
    CHECK(task_current_id() == -1);
}

int main(void)
{
    test_init_and_empty_run();
    test_run_multiple_tasks();
    test_voluntary_yield_abc();

    if (failures) {
        fprintf(stderr, "test_scheduler: %d check(s) failed\n", failures);
        return 1;
    }
    printf("test_scheduler: all checks passed\n");
    return 0;
}