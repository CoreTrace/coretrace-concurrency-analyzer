// SPDX-License-Identifier: Apache-2.0
// main starts idle into the task's own handle and keeps the task's own address in the task's self
// field; given an argument, main then reads the self and for_peer fields together as one vector of
// two words and hands it by value to a helper, which takes the task's address back out of it and
// points the field at another task. main starts the writer, handed the task, into the handle
// reached through the field, and the writer copies the field into for_peer under the lock. main
// then keeps the task's own address in the field again and joins the copy it takes through it.
// Given an argument, the writer went into the other task's handle and the join waits for idle, the
// wrong thread, while main reads shared and the writer may run, never joined; given none, the
// writer replaced idle's handle and the join waits for it, idle staying unjoined.
// Expected: main's read of shared races with the writer, and idle's creation is reported as never
// joined, which it is when main is given no argument; nothing else (#241).
#include <pthread.h>
#include <stddef.h>
#include <string.h>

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

typedef long Words __attribute__((vector_size(16), may_alias, aligned(8)));

static void redirect_from(Words words)
{
    struct Task* task;
    memcpy(&task, &words, sizeof task);
    task->self = &other;
}

int main(int argc, char** argv)
{
    (void)argv;
    struct Task task = {0};
    pthread_create(&task.thread, NULL, idle, NULL);
    task.self = &task;
    if (argc > 1)
        redirect_from(*(Words*)&task.self);
    pthread_create(&task.self->thread, NULL, writer, &task);
    pthread_mutex_lock(&handles);
    task.self = &task;
    pthread_t first = task.self->thread;
    pthread_mutex_unlock(&handles);
    pthread_join(first, NULL);
    return shared;
}
