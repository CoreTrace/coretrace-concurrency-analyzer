// SPDX-License-Identifier: Apache-2.0
// The writer writes in elements of the pool that holds its handle: a field of the one an index
// picks, itself and through a function, a field of each one, and a text in one, under the lock main
// reads its handle with. No such field is a handle, in any element: main's join ends the writer
// before main reads shared (#241, #267).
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

static struct Worker workers[4];
static int next;
static pthread_mutex_t guard = PTHREAD_MUTEX_INITIALIZER;
static int shared;

static void mark(struct Worker* one)
{
    one->done += 1;
}

static void* writer(void* argument)
{
    (void)argument;
    pthread_mutex_lock(&guard);
    workers[next & 3].done = 1;
    mark(&workers[next & 3]);
    for (struct Worker* one = workers; one != workers + 4; ++one)
        one->done = 2;
    strcpy(workers[next & 3].name, "last");
    pthread_mutex_unlock(&guard);
    shared += 1;
    return NULL;
}

int main(void)
{
    pthread_create(&workers[1].thread, NULL, writer, NULL);
    pthread_mutex_lock(&guard);
    pthread_t started = workers[1].thread;
    pthread_mutex_unlock(&guard);
    pthread_join(started, NULL);
    return shared;
}
