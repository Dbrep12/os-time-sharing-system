/* Unit tests for src/queue.c (T12). */
#include <stdio.h>

#include "sched_internal.h"

static int failures;

#define CHECK(cond)                                                         \
    do {                                                                    \
        if (!(cond)) {                                                      \
            fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
            failures++;                                                     \
        }                                                                   \
    } while (0)

static void test_empty_queue(void)
{
    CHECK(queue_is_empty() == 1);
    CHECK(queue_dequeue() == NULL);
    CHECK(queue_is_empty() == 1);
}

static void test_one_task(void)
{
    task_t a = { .id = 1, .state = TASK_READY, .next = NULL };

    queue_enqueue(&a);
    CHECK(queue_is_empty() == 0);
    CHECK(queue_dequeue() == &a);
    CHECK(queue_is_empty() == 1);
    CHECK(queue_dequeue() == NULL);
}

static void test_fifo_order(void)
{
    task_t a = { .id = 1, .state = TASK_READY, .next = NULL };
    task_t b = { .id = 2, .state = TASK_READY, .next = NULL };
    task_t c = { .id = 3, .state = TASK_READY, .next = NULL };

    queue_enqueue(&a);
    queue_enqueue(&b);
    queue_enqueue(&c);
    CHECK(queue_is_empty() == 0);

    CHECK(queue_dequeue() == &a);
    CHECK(queue_dequeue() == &b);
    CHECK(queue_dequeue() == &c);
    CHECK(queue_is_empty() == 1);
    CHECK(queue_dequeue() == NULL);
}

static void test_round_robin_requeue(void)
{
    task_t a = { .id = 1, .state = TASK_READY, .next = NULL };
    task_t b = { .id = 2, .state = TASK_READY, .next = NULL };

    queue_enqueue(&a);
    queue_enqueue(&b);

    task_t *first = queue_dequeue();
    CHECK(first == &a);
    queue_enqueue(first);

    CHECK(queue_dequeue() == &b);
    CHECK(queue_dequeue() == &a);
    CHECK(queue_is_empty() == 1);
}

int main(void)
{
    test_empty_queue();
    test_one_task();
    test_fifo_order();
    test_round_robin_requeue();

    if (failures) {
        fprintf(stderr, "test_queue: %d check(s) failed\n", failures);
        return 1;
    }
    printf("test_queue: all checks passed\n");
    return 0;
}