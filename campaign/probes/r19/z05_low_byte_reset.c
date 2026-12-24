// Truth: two runs: the reset clears the low byte only of 256.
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
    i.all = 0;
    for (int outer = 0; outer < 2; ++outer)
        for (i.low = 0; i.all < 1; i.all += 1)
            seen += run();
    return seen;
}
