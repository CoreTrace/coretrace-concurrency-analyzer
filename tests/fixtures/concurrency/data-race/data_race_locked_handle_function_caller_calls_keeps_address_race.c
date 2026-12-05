// SPDX-License-Identifier: Apache-2.0
// A helper restarts the thread on the pointer a global holds, which a function its caller calls set
// to the handle's object. The thread replaces its handle under the lock every join reads the handle
// under, so the handle itself does not race (#241).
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
static struct Task* registry;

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
    pthread_mutex_unlock(&handles);
    shared += 1;
    return NULL;
}
static void restart(struct Task* task)
{
    {
        pthread_mutex_lock(&handles);
        pthread_t joined = task->thread;
        pthread_mutex_unlock(&handles);
        pthread_join(joined, NULL);
    }
    pthread_create(&task->thread, NULL, rewriting, registry);
}

static void remember(struct Task* task)
{
    registry = task;
}

int main(int argc, char** argv)
{
    (void)argc;
    (void)argv;
    struct Task task = {0};
    struct Task other = {0};
    (void)other;
    pthread_create(&task.spare, NULL, idle, NULL);
    pthread_create(&task.thread, NULL, run, &task);
    remember(&task);
    restart(&task);
    {
        pthread_mutex_lock(&handles);
        pthread_t joined = task.thread;
        pthread_mutex_unlock(&handles);
        pthread_join(joined, NULL);
    }
    int seen = shared;
    pthread_join(task.spare, NULL);
    return seen;
}
