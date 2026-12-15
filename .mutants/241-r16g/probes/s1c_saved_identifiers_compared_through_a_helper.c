// SPDX-License-Identifier: Apache-2.0
#include <pthread.h>
#include <stddef.h>

struct Task
{
    pthread_t thread;
    pthread_t spare;
    struct Task* self;
};

static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t changed = PTHREAD_COND_INITIALIZER;
static int saved;
static int replaced;
static int shared;
static struct Task task;
static struct Task other;

static void* idle(void* argument)
{
    (void)argument;
    return NULL;
}

static void* writer(void* argument)
{
    struct Task* held = argument;
    pthread_mutex_lock(&lock);
    while (!saved)
        pthread_cond_wait(&changed, &lock);
    held->thread = held->spare;
    replaced = 1;
    pthread_cond_broadcast(&changed);
    pthread_mutex_unlock(&lock);
    shared += 1;
    return NULL;
}

static int same_thread(pthread_t first, pthread_t second)
{
    return pthread_equal(first, second);
}

static int run(void)
{
    struct Task* previous = task.self;
    task.self = &task;
    if (previous != NULL)
        previous->self = &other;
    pthread_mutex_lock(&lock);
    saved = 0;
    replaced = 0;
    pthread_create(&task.self->thread, NULL, writer, &other);
    pthread_t started = task.self->thread;
    saved = 1;
    pthread_cond_broadcast(&changed);
    while (!replaced)
        pthread_cond_wait(&changed, &lock);
    pthread_mutex_unlock(&lock);
    pthread_t first = task.self->thread;
    pthread_join(task.self->thread, NULL);
    int seen = shared;
    if (!same_thread(first, started))
        pthread_join(started, NULL);
    return seen;
}

int main(void)
{
    pthread_create(&other.spare, NULL, idle, NULL);
    int seen = run();
    return seen + run();
}
