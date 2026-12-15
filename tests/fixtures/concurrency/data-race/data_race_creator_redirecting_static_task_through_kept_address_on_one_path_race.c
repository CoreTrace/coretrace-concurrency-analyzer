// SPDX-License-Identifier: Apache-2.0
// main starts idle into its static task's handle, keeps the task's own address in the task's self
// field and its address in a global pointer; given an argument, it points the field at another task
// through that pointer. main starts the writer, handed the task, into the handle reached through
// the field, and the writer copies the field into for_peer under the lock. main then keeps the
// task's own address in the field again, joins the copy it takes through it and reads shared. Given
// an argument, the writer went into the other task's handle: the join waits for idle, the wrong
// thread, main's read races with the writer, and main joins the writer through the other task's
// handle only after that read. Given none, the writer replaced idle's handle and the join waits for
// it, idle staying unjoined.
// Expected: main's read of shared races with the writer, and idle's creation is reported as never
// joined, which it is when main is given no argument; nothing else, the writer being joined on
// every path (#241).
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
static struct Task task;
static struct Task* kept;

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

int main(int argc, char** argv)
{
    (void)argv;
    pthread_create(&task.thread, NULL, idle, NULL);
    task.self = &task;
    kept = &task;
    if (argc > 1)
        kept->self = &other;
    pthread_create(&task.self->thread, NULL, writer, &task);
    pthread_mutex_lock(&handles);
    task.self = &task;
    pthread_t first = task.self->thread;
    pthread_mutex_unlock(&handles);
    pthread_join(first, NULL);
    int seen = shared;
    if (argc > 1)
        pthread_join(other.thread, NULL);
    return seen;
}
