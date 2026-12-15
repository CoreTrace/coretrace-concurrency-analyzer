// SPDX-License-Identifier: Apache-2.0
// A function writes the value of the task its parameter's object points to before calling the
// helper: the write reaches the task, which main keeps apart from the parameter's object, not the
// fields the helper reads, so what the helper reads there is what main left, and the thread is
// handed the other task. The thread swaps the other task's handles under the lock, signals, and the
// helper's join ends it before the helper reads shared (#241).
// Expected: nothing.
#include <pthread.h>
#include <stdatomic.h>
#include <stddef.h>

struct Task
{
    int value;
    pthread_t thread;
    pthread_t spare;
    struct Task* self;
};

static int shared;
static pthread_mutex_t handles = PTHREAD_MUTEX_INITIALIZER;
static atomic_int swapped;

static void* idle(void* argument)
{
    (void)argument;
    return NULL;
}
static void* rewriting(void* argument)
{
    struct Task* task = argument;
    pthread_mutex_lock(&handles);
    task->thread = task->spare;
    task->spare = pthread_self();
    pthread_mutex_unlock(&handles);
    atomic_store_explicit(&swapped, 1, memory_order_release);
    shared += 1;
    return NULL;
}

struct Ctl
{
    struct Task* task;
    struct Task* handed;
};

static int start(struct Ctl* ctl)
{
    pthread_mutex_lock(&handles); // the swap waits until pthread_create has stored the handle
    pthread_create(&ctl->task->thread, NULL, rewriting, ctl->handed);
    pthread_mutex_unlock(&handles);
    while (!atomic_exchange_explicit(&swapped, 0, memory_order_acquire))
    {
    }
    {
        pthread_mutex_lock(&handles);
        pthread_t joined = ctl->task->thread;
        pthread_mutex_unlock(&handles);
        pthread_join(joined, NULL);
    }
    return shared;
}

static int prepare(struct Ctl* ctl)
{
    ctl->task->value = 1;
    return start(ctl);
}

int main(void)
{
    struct Task task = {0};
    struct Task other = {0};
    struct Ctl ctl = {&task, &other};
    pthread_create(&task.spare, NULL, idle, NULL);
    int seen = prepare(&ctl);
    {
        pthread_mutex_lock(&handles);
        pthread_t spare = task.spare;
        pthread_mutex_unlock(&handles);
        pthread_join(spare, NULL);
    }
    return seen;
}
