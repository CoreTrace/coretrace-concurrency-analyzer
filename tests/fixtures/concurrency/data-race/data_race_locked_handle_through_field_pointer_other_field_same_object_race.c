// SPDX-License-Identifier: Apache-2.0
// The handle is reached through one field pointer, and the thread is handed another field's
// pointer, set to the same object. The thread swaps its handle and the spare's under the lock every
// join reads the handles under, so neither handle races, and then signals. A join of the thread
// waits for the signal before reading the handle: when the thread holds the handle's object, the
// join ends the spare, and the final join of the spare's handle ends the thread (#241).
// Expected: main's read of shared after its join races with rewriting, and nothing else.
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
static void* run(void* argument)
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
struct App
{
    struct Task* server;
    struct Task* config;
};
static void start_on_config(struct App* app, void* (*entry)(void*))
{
    pthread_mutex_lock(&handles); // the swap waits until pthread_create has stored the handle
    pthread_create(&app->server->thread, NULL, entry, app->config);
    pthread_mutex_unlock(&handles);
}

int main(void)
{
    struct Task task = {0};
    struct Task other = {0};
    struct App app = {&task, &other};
    pthread_create(&task.spare, NULL, idle, NULL);
    app.config = &task;
    start_on_config(&app, rewriting);
    while (!atomic_exchange_explicit(&swapped, 0, memory_order_acquire))
    {
    }
    {
        pthread_mutex_lock(&handles);
        pthread_t joined = app.server->thread;
        pthread_mutex_unlock(&handles);
        pthread_join(joined, NULL);
    }
    int seen = shared;
    {
        pthread_mutex_lock(&handles);
        pthread_t spare = task.spare;
        pthread_mutex_unlock(&handles);
        pthread_join(spare, NULL);
    }
    return seen;
}
