// SPDX-License-Identifier: Apache-2.0
// The helper saves the identifier under the gate while another thread, started on the same task,
// writes another field of it without the gate: the bytes it writes miss the handle, so the join of
// the copy ends the writer (#241). Expected: nothing.
#include <pthread.h>
#include <stddef.h>
struct Task
{
    int value;
    pthread_t thread;
    pthread_t spare;
};
static int shared;
static pthread_mutex_t gate = PTHREAD_MUTEX_INITIALIZER;
static void* idle(void* argument)
{
    (void)argument;
    return NULL;
}
static void* writer(void* argument)
{
    (void)argument;
    shared += 1;
    return NULL;
}
static void* meddler(void* argument)
{
    struct Task* task = argument;
    task->value = 1;
    return NULL;
}
static pthread_t start(struct Task* task)
{
    pthread_mutex_lock(&gate);
    pthread_create(&task->thread, NULL, writer, NULL);
    pthread_t saved = task->thread;
    pthread_mutex_unlock(&gate);
    return saved;
}
int main(void)
{
    struct Task task = {0};
    pthread_t meddling;
    pthread_create(&task.spare, NULL, idle, NULL);
    pthread_create(&meddling, NULL, meddler, &task);
    pthread_t saved = start(&task);
    pthread_join(saved, NULL);
    int seen = shared;
    pthread_join(meddling, NULL);
    pthread_join(task.spare, NULL);
    return seen;
}
