// Truth: nothing: no code elsewhere reaches the task.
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
static void keep(struct Task* kept)
{
    kept->self = kept;
}

int main(int argc, char** argv)
{
    (void)argc;
    (void)argv;
    keep(&task);
    pthread_create(&task.thread, NULL, writer, &task);
    pthread_join(task.thread, NULL);
    return shared;
}
