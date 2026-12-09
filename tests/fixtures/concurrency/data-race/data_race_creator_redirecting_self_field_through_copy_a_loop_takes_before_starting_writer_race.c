// SPDX-License-Identifier: Apache-2.0
// main starts idle into its task's own handle. In a loop run twice, it copies the task's self field
// into a local, then keeps the task's own address there: the second round copies the task's own
// address. Through that copy, main points the field at another task before starting the writer,
// handed the task, into the handle reached through the field: the writer goes into the other task's
// handle. The join of the task's own handle waits for idle, and main reads shared while the writer
// may run. The writer is joined last, through the field (#241).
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
    pthread_create(&task.thread, NULL, idle, NULL);
    task.self = &other;
    struct Task* kept;
    int round = 0;
    do
    {
        kept = task.self;
        task.self = &task;
    } while (++round < 2);
    kept->self = &other;
    pthread_create(&task.self->thread, NULL, writer, &task);
    pthread_join(task.thread, NULL);
    int seen = shared;
    pthread_mutex_lock(&handles);
    pthread_t second = task.self->thread;
    pthread_mutex_unlock(&handles);
    pthread_join(second, NULL);
    return seen;
}
