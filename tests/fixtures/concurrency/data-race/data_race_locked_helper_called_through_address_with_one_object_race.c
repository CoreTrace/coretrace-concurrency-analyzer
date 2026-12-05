// SPDX-License-Identifier: Apache-2.0
// A helper whose address is taken, called through it with one object for both parameters, reads
// shared after its own join. The thread replaces its handle under the lock every join reads the
// handle under, so the handle itself does not race (#241).
// Expected: work's read of shared after its join races with rewriting, and nothing else.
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
static int work(struct Task* task, struct Task* other)
{
    pthread_create(&task->thread, NULL, rewriting, other);
    {
        pthread_mutex_lock(&handles);
        pthread_t joined = task->thread;
        pthread_mutex_unlock(&handles);
        pthread_join(joined, NULL);
    }
    return shared;
}

int main(void)
{
    struct Task task = {0};
    struct Task other = {0};
    (void)other;
    pthread_create(&task.spare, NULL, idle, NULL);
    int (*call)(struct Task*, struct Task*) = work;
    work(&task, &other);
    call(&task, &task);
    int seen = 0;
    pthread_join(task.spare, NULL);
    return seen;
}
