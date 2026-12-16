// SPDX-License-Identifier: Apache-2.0
// A helper reads, in the object it is handed, the object to start a thread into the handle of,
// and from another field the object to hand the thread: main stored two objects there (#241).
// Expected: no race: main's join waits for rewriting.
#include <pthread.h>
#include <stddef.h>

struct Task
{
    int value;
    pthread_t thread;
    pthread_t spare;
};

static int shared;

/* Gives the spare handle a thread to name. */
static void* idle(void* argument)
{
    (void)argument;
    return NULL;
}

/* Installs the spare's handle in place of its own, then writes shared. */
static void* rewriting(void* argument)
{
    struct Task* task = argument;
    task->thread = task->spare;
    shared += 1;
    return NULL;
}

/* Writes the task's value, not its handle, then shared. */
static void* valuing(void* argument)
{
    struct Task* task = argument;
    task->value = 1;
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

static void start_on_config(struct App* app, void* (*entry)(void*))
{
    pthread_create(&app->server->thread, NULL, entry, app->config);
}

int main(void)
{
    struct Task task = {0};
    struct Task other = {0};
    struct App app = {&task, &other};
    pthread_create(&task.spare, NULL, idle, NULL);
    start_on_config(&app, rewriting);
    pthread_join(app.server->thread, NULL);
    int seen = shared;
    pthread_join(task.spare, NULL);
    return seen;
}
