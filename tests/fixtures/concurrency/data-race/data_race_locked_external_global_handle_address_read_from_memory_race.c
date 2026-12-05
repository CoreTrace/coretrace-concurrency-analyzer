// SPDX-License-Identifier: Apache-2.0
// The handle lies in a global other units may name, and the thread is handed its address read from
// memory. The thread replaces its handle under the lock every join reads the handle under, so the
// handle itself does not race (#241).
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
static void* rewriting(void* argument)
{
    struct Task* task = argument;
    pthread_mutex_lock(&handles);
    task->thread = task->spare;
    pthread_mutex_unlock(&handles);
    shared += 1;
    return NULL;
}
struct Task holder;

int main(void)
{
    struct Task other = {0};
    (void)other;
    pthread_create(&holder.spare, NULL, idle, NULL);
    registry = &holder;
    pthread_create(&holder.thread, NULL, rewriting, registry);
    {
        pthread_mutex_lock(&handles);
        pthread_t joined = holder.thread;
        pthread_mutex_unlock(&handles);
        pthread_join(joined, NULL);
    }
    int seen = shared;
    pthread_join(holder.spare, NULL);
    return seen;
}
