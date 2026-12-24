// Truth: 2/0: the handle written by both, and the join may wait for idle.
#include <pthread.h>
#include <stddef.h>

struct Task
{
    pthread_t thread;
    pthread_t spare;
    struct Task* self;
};

static int shared;

static void* idle(void* argument)
{
    (void)argument;
    return NULL;
}

static void* writer(void* argument)
{
    struct Task* task = argument;
    if (shared > 3)
        task->thread = pthread_self();
    else
        task->thread = task->spare;
    shared += 1;
    return NULL;
}

int main(void)
{
    struct Task task;
    task.self = &task;
    pthread_create(&task.spare, NULL, idle, NULL);
    pthread_detach(task.spare);
    pthread_create(&task.thread, NULL, writer, &task);
    pthread_join(task.thread, NULL);
    return shared;
}
