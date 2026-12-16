// SPDX-License-Identifier: Apache-2.0
// A function joins the producer into the field it reads next, then starts the consumer on what that
// field holds: the producer's result, a global, and not the local main stored there before. The
// consumer writes the global; main reads its own local before joining the consumer, and the global
// after, so nothing races. The join writes the field the read sees, so the caller's store does not
// tell what the consumer holds (#241).
// Expected: nothing.
#include <pthread.h>
#include <stddef.h>

struct Data
{
    int value;
};

struct Task
{
    pthread_t thread;
    pthread_t worker;
    struct Data* next;
};

static struct Data second;

static void* produce(void* argument)
{
    (void)argument;
    return &second;
}

static void* consume(void* argument)
{
    struct Data* data = argument;
    data->value = 1;
    return NULL;
}

static void relay(struct Task* task)
{
    pthread_join(task->thread, (void**)&task->next);
    pthread_create(&task->worker, NULL, consume, task->next);
}

int main(void)
{
    struct Data first = {0};
    struct Task task = {.next = &first};
    pthread_create(&task.thread, NULL, produce, NULL);
    relay(&task);
    int seen = first.value;
    pthread_join(task.worker, NULL);
    return seen + second.value;
}
