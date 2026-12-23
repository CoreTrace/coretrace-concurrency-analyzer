// SPDX-License-Identifier: Apache-2.0
// The writer hands fields of the task it is given to fprintf and snprintf and signals its
// condition: these calls keep no pointer to the task, and write no handle. start and stop start the
// writer into the task's handle and join it, before main reads shared (#241, #267).
// Expected: no data race and no missing join.
#include <pthread.h>
#include <stddef.h>
#include <stdio.h>

struct Task
{
    int ready;
    char name[16];
    pthread_t thread;
    pthread_mutex_t lock;
    pthread_cond_t changed;
};

static int shared;

static void* writer(void* argument)
{
    struct Task* task = argument;
    fprintf(stderr, "%s\n", task->name);
    snprintf(task->name, sizeof task->name, "%d", 3);
    pthread_mutex_lock(&task->lock);
    task->ready = 1;
    pthread_cond_signal(&task->changed);
    pthread_mutex_unlock(&task->lock);
    shared += 1;
    return NULL;
}

static void start(struct Task* one)
{
    pthread_create(&one->thread, NULL, writer, one);
}

static void stop(struct Task* one)
{
    pthread_join(one->thread, NULL);
}

int main(void)
{
    struct Task task = {0};
    pthread_mutex_init(&task.lock, NULL);
    pthread_cond_init(&task.changed, NULL);
    start(&task);
    pthread_mutex_lock(&task.lock);
    while (!task.ready)
        pthread_cond_wait(&task.changed, &task.lock);
    pthread_mutex_unlock(&task.lock);
    stop(&task);
    return shared;
}
