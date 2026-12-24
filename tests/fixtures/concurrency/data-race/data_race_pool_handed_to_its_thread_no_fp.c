// SPDX-License-Identifier: Apache-2.0
// The writer is handed the pool that holds its handle, and writes in the worker an index picks: a
// field, itself and through a function, and a name it copies there, under the lock main reads its
// handle with. None is a handle: main's join ends the writer before main reads shared (#241, #267).
// Expected: no data race and no missing join.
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

static void mark(struct Worker* one)
{
    one->done += 1;
}

static void call(char* name, const char* word, size_t length)
{
    memcpy(name, word, length);
}

static void* writer(void* argument)
{
    struct Pool* pool = argument;
    pthread_mutex_lock(&guard);
    struct Worker* one = &pool->workers[pool->next & 3];
    one->done = 1;
    mark(&pool->workers[pool->next & 3]);
    call(one->name, "last", strlen("last") + 1);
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
