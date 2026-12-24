// SPDX-License-Identifier: Apache-2.0
// The writer is handed the pool that holds its handle, and has a function clear the worker an index
// picks, under the lock main reads its handle with: that worker may be the writer, and main's join
// may not wait for it (#241, #267).
// Expected: one data race, main's read of shared against the writer's increment, and no missing
// join.
#include <pthread.h>
#include <stddef.h>
#include <string.h>

struct Worker
{
    int done;
    pthread_t thread;
    char name[8];
};

struct Pool
{
    int next;
    struct Worker workers[4];
};

static pthread_mutex_t guard = PTHREAD_MUTEX_INITIALIZER;
static int shared;

static void clear(void* bytes, size_t length)
{
    memset(bytes, 0, length);
}

static void* writer(void* argument)
{
    struct Pool* pool = argument;
    pthread_mutex_lock(&guard);
    clear(&pool->workers[pool->next & 3], sizeof pool->workers[0]);
    pthread_mutex_unlock(&guard);
    shared += 1;
    return NULL;
}

int main(void)
{
    struct Pool pool = {0};
    pthread_create(&pool.workers[1].thread, NULL, writer, &pool);
    pthread_mutex_lock(&guard);
    pthread_t started = pool.workers[1].thread;
    pthread_mutex_unlock(&guard);
    pthread_join(started, NULL);
    return shared;
}
