// Truth: three runs (the low byte stays 0).
#include <pthread.h>
#include <stddef.h>

struct Task
{
    pthread_t thread;
    pthread_t spare;
    struct Task* self;
};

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
    held->thread = held->spare;
    shared += 1;
    return NULL;
}

static int run(void)
{
    struct Task* previous = task.self;
    task.self = &task;
    if (previous != NULL)
        previous->self = &other;
    pthread_create(&task.self->thread, NULL, writer, &other);
    pthread_join(task.self->thread, NULL);
    return shared;
}

int main(int argc, char** argv)
{
    (void)argc;
    (void)argv;
    pthread_create(&other.spare, NULL, idle, NULL);
    int seen = 0;
    union
    {
        int all;
        unsigned char low;
    } i;
    for (i.all = 0; i.low < 1; i.all += 256)
    {
        run();
        if (++seen > 2)
            break;
    }
    return seen;
}
