// SPDX-License-Identifier: Apache-2.0
// The helper starts the thread into the handle of the task a field of its parameter points to, and
// hands it the pointer a global holds, which main set to that task: what the caller left in its
// object and a pointer read from memory may be one object, which only the callers can tell. The
// thread swaps its handle and the spare's under the lock every join reads the handles under, so
// neither handle races, and then signals; the helper waits for the signal before its join, which
// ends the spare when the thread holds the handle's object, and main ends the thread last, through
// the spare's handle (#241).
// Expected: the helper's read of shared after its join races with rewriting, and nothing else.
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
};

static struct Task* current;

static int start(struct Ctl* ctl)
{
    pthread_mutex_lock(&handles); // the swap waits until pthread_create has stored the handle
    pthread_create(&ctl->task->thread, NULL, rewriting, current);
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

int main(void)
{
    struct Task task = {0};
    struct Ctl ctl = {&task};
    current = &task;
    pthread_create(&task.spare, NULL, idle, NULL);
    int seen = start(&ctl);
    {
        pthread_mutex_lock(&handles);
        pthread_t spare = task.spare;
        pthread_mutex_unlock(&handles);
        pthread_join(spare, NULL);
    }
    return seen;
}
