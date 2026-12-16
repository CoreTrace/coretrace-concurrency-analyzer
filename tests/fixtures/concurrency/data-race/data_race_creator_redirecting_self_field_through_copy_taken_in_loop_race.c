// SPDX-License-Identifier: Apache-2.0
// main starts idle into the handle its task's self field leads to while the field holds another
// task's address. In a loop run twice, it copies the field into a local, then keeps the task's own
// address there: the second round copies the task's own address. main starts the writer, handed the
// task, into the handle reached through the field and, through the local copy, points the field at
// the other task again before the join of the copy it takes through it: that join waits for idle,
// and main reads shared while the writer may run. The last join, back through the task's own
// address, ends the writer (#241).
// Expected: main's read of shared races with the writer, and nothing else.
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

int main(void)
{
    struct Task task = {0};
    task.self = &other;
    pthread_create(&task.self->thread, NULL, idle, NULL);
    struct Task* kept;
    int round = 0;
    do
    {
        kept = task.self;
        task.self = &task;
    } while (++round < 2);
    pthread_create(&task.self->thread, NULL, writer, &task);
    pthread_mutex_lock(&handles);
    kept->self = &other;
    pthread_t first = task.self->thread;
    pthread_mutex_unlock(&handles);
    pthread_join(first, NULL);
    int seen = shared;
    pthread_mutex_lock(&handles);
    kept->self = &task;
    pthread_t second = task.self->thread;
    pthread_mutex_unlock(&handles);
    pthread_join(second, NULL);
    return seen;
}
