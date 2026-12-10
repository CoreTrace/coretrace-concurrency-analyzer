// SPDX-License-Identifier: Apache-2.0
// main copies its static task's self field, holding another task's address, into a local and starts
// idle into the handle that copy leads to, and copies the whole task aside; only then does it keep
// the task's own address in the field, start the writer, handed the task, into the handle reached
// through the field and join the copy it takes through it. The writer copies the field into
// for_peer under the lock. main runs once, and both copies were taken before the field held the
// task's address, so neither leads back to the task: the join waits for the writer before main
// reads shared (#241).
// Expected: nothing.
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
    task.self = &other;
    struct Task* kept = task.self;
    pthread_create(&kept->thread, NULL, idle, NULL);
    struct Task snapshot = task;
    task.self = &task;
    pthread_create(&task.self->thread, NULL, writer, &task);
    pthread_mutex_lock(&handles);
    pthread_t first = task.self->thread;
    pthread_mutex_unlock(&handles);
    pthread_join(first, NULL);
    int seen = shared;
    pthread_join(other.thread, NULL);
    return seen + snapshot.value;
}
