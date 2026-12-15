// SPDX-License-Identifier: Apache-2.0
// main keeps its task's own address in the task's self field, then writes the task through that
// field in every way it can before starting the writer: a store, one on one path only, an atomic
// update and exchange, a fill and a copy of bytes, checked or not, a lock set up there and a helper
// writing through what it is handed. The writer, handed the task, copies the field into for_peer.
// Every one of those writes is done before the writer starts, so none can replace its handle: the
// join of the task's handle waits for the writer before main reads shared (#241).
// Expected: nothing.
#include <pthread.h>
#include <stddef.h>
#include <string.h>

struct Task
{
    int value;
    pthread_t thread;
    struct Task* self;
    struct Task* for_peer;
    pthread_mutex_t lock;
};

static int shared;

static void* writer(void* argument)
{
    struct Task* task = argument;
    task->for_peer = task->self;
    shared += 1;
    return NULL;
}

static void set_value(struct Task* task)
{
    task->value = 2;
}

int main(int argc, char** argv)
{
    (void)argv;
    struct Task task = {0};
    task.self = &task;
    task.self->value = 1;
    if (argc > 1)
        task.self->value = 3;
    __atomic_fetch_add(&task.self->value, 1, __ATOMIC_RELAXED);
    int expected = 0;
    __atomic_compare_exchange_n(&task.self->value, &expected, 1, 0, __ATOMIC_RELAXED,
                                __ATOMIC_RELAXED);
    memset(&task.self->value, 0, sizeof(int));
    __builtin___memset_chk(&task.self->value, 0, sizeof(int),
                           __builtin_object_size(&task.self->value, 0));
    int one = 1;
    memcpy(&task.self->value, &one, sizeof one);
    pthread_mutex_init(&task.self->lock, NULL);
    set_value(task.self);
    pthread_create(&task.thread, NULL, writer, &task);
    pthread_join(task.thread, NULL);
    return shared;
}
