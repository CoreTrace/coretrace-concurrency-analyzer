// SPDX-License-Identifier: Apache-2.0
// main keeps the task's address in its self field and copies the field into a local, which it only
// compares with null; it then starts the writer into the handle it reaches through the field, and
// joins the copy it takes through the same field. The writer copies the field into for_peer under
// the lock and writes nothing else of the task: the field holds the task's own address all along,
// so the join waits for the writer before main reads shared (#241).
// Expected: nothing.
#include <pthread.h>
#include <stdatomic.h>
#include <stddef.h>

struct Task
{
    int value;
    pthread_t thread;
    struct Task* self;
    struct Task* for_peer;
};

static pthread_t spare;
static pthread_mutex_t handles = PTHREAD_MUTEX_INITIALIZER;
static atomic_int changed;
static int shared;

static void* idle(void* argument)
{
    (void)argument;
    return NULL;
}

static void* writer(void* argument)
{
    struct Task* task = argument;
    pthread_mutex_lock(&handles);
    task->for_peer = task->self;
    pthread_mutex_unlock(&handles);
    while (!atomic_load_explicit(&changed, memory_order_acquire))
    {
    }
    shared += 1;
    return NULL;
}

int main(void)
{
    struct Task task = {0};
    task.self = &task;
    struct Task* copy = task.self;
    if (copy == NULL)
        return 1;
    pthread_create(&spare, NULL, idle, NULL);
    pthread_create(&task.self->thread, NULL, writer, &task);
    atomic_store_explicit(&changed, 1, memory_order_release);
    pthread_mutex_lock(&handles);
    pthread_t first = task.self->thread;
    pthread_mutex_unlock(&handles);
    pthread_join(first, NULL);
    int seen = shared;
    pthread_mutex_lock(&handles);
    pthread_t second = spare;
    pthread_mutex_unlock(&handles);
    pthread_join(second, NULL);
    return seen;
}
