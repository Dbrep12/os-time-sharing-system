/* FIFO ready queue linking tasks via task_t.next (no malloc, O(1)). */
#include "sched_internal.h"

static task_t *head = NULL;
static task_t *tail = NULL;

void queue_enqueue(task_t *t)
{
    if (t == NULL)
        return;

    t->next = NULL;
    if (tail == NULL) {
        head = t;
        tail = t;
    } else {
        tail->next = t;
        tail = t;
    }
}

task_t *queue_dequeue(void)
{
    if (head == NULL)
        return NULL;

    task_t *t = head;
    head = head->next;
    if (head == NULL)
        tail = NULL;

    t->next = NULL;
    return t;
}

int queue_is_empty(void)
{
    return head == NULL;
}