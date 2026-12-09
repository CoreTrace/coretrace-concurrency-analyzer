// SPDX-License-Identifier: Apache-2.0
// main starts idle into the first task's handle, keeps the second task's address in the first
// task's self field, and, given an argument, the first task's own address instead: both lie in
// the same pair. It starts the writer, handed the first task, into the handle reached through the
// field, and the writer copies the field into for_peer under the lock. main then keeps the first
// task's address in the field and joins the copy it takes through it. Given no argument, the writer
// went into the second task's handle and the join waits for idle, the wrong thread, while main
// reads shared and the writer may run, never joined; given one, the writer replaced idle's handle
// and the join waits for it, idle staying unjoined.
// Expected: main's read of shared races with the writer, and idle's creation is reported as never
// joined, which it is when main is given an argument; nothing else (#241).
#include <pthread.h>
#include <stddef.h>

struct Task
{
    int value;
    pthread_t thread;
    struct Task* self;
    struct Task* for_peer;
};

static struct Task other;
static pthread_mutex_t handles = PTHREAD_MUTEX_INITIALIZER;
static int shared;

static void* idle(void* argument)
{
    (void)argument;
    return NULL;
}

static void* writer(void* argument)
{
    struct Task* task = argument;
    pthread_mutex_lock(&handles);
    task->for_peer = task->self;
    pthread_mutex_unlock(&handles);
    shared += 1;
    return NULL;
}

struct Pair
{
    struct Task first;
    struct Task second;
};

int main(int argc, char** argv)
{
    (void)argv;
    struct Pair pair = {0};
    pthread_create(&pair.first.thread, NULL, idle, NULL);
    pair.first.self = &pair.second;
    if (argc > 1)
        pair.first.self = &pair.first;
    pthread_create(&pair.first.self->thread, NULL, writer, &pair.first);
    pthread_mutex_lock(&handles);
    pair.first.self = &pair.first;
    pthread_t first = pair.first.self->thread;
    pthread_mutex_unlock(&handles);
    pthread_join(first, NULL);
    return shared;
}
