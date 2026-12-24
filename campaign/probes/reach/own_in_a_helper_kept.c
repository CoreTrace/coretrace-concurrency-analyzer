// Truth: 1/0: the handle written by both; it always names the writer.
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

static void publish(struct Task* task)
{
    task->thread = pthread_self();
}

static void* writer(void* argument)
{
    struct Task* task = argument;
    publish(task);
    shared += 1;
    return NULL;
}

int main(void)
{
    struct Task task;
    task.self = &task;
    pthread_create(&task.thread, NULL, writer, &task);
    pthread_join(task.thread, NULL);
    return shared;
}
