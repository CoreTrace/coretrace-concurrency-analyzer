// SPDX-License-Identifier: Apache-2.0
// main, which runs once, keeps its static task's address in the task's self field, copies the field
// into a local and points the field at the other task through that copy; only then does it start
// the writer, handed the task, into the handle reached through the field, and join the copy it
// takes through the same field. Both reads find the other task, and nothing writes the field after
// the first: the join waits for the writer, which writes nothing but for_peer in the task, before
// main reads shared (#241).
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

static struct Task other;

static struct Task task;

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
    task.self = &task;
    struct Task* copy = task.self;
    copy->self = &other;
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
