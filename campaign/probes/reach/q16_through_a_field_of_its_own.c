// Truth: nothing: no code elsewhere reaches the task (the field is not known to lead to the task: a refusal is only less precise).
#include <pthread.h>
#include <stddef.h>
#include <string.h>

struct Task
{
    pthread_t thread;
    struct Task* self;
    struct Task* peer;
};

struct Task shown;
void report(void);
void report_of(struct Task* seen);
void report_any(void* seen);

static int shared;
static struct Task task;
static struct Task hidden;

static void* writer(void* argument)
{
    (void)argument;
    report();
    shared += 1;
    return NULL;
}

int main(int argc, char** argv)
{
    (void)argc;
    (void)argv;
    task.self = &task;
    task.self->self->self = &task;
    pthread_create(&task.thread, NULL, writer, &task);
    pthread_join(task.thread, NULL);
    return shared;
}
