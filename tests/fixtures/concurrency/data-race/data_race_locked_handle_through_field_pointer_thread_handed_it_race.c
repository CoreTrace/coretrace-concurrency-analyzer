// SPDX-License-Identifier: Apache-2.0
// The handle is reached through a field holding a pointer to its object, and the thread is handed
// that object. The thread replaces its handle under the lock every join reads the handle under, so
// the handle itself does not race (#241).
// Expected: main's read of shared after its join races with rewriting, and nothing else.
#include <pthread.h>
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
    pthread_mutex_unlock(&handles);
    shared += 1;
    return NULL;
}
struct App
{
    struct Task* server;
    struct Task* config;
};
static void start(struct App* app, void* (*entry)(void*))
{
    pthread_create(&app->server->thread, NULL, entry, app->server);
}
int main(void)
{
    struct Task task = {0};
    struct Task other = {0};
    struct App app = {&task, &other};
    pthread_create(&task.spare, NULL, idle, NULL);
    start(&app, rewriting);
    {
        pthread_mutex_lock(&handles);
        pthread_t joined = app.server->thread;
        pthread_mutex_unlock(&handles);
        pthread_join(joined, NULL);
    }
    int seen = shared;
    pthread_join(task.spare, NULL);
    return seen;
}
