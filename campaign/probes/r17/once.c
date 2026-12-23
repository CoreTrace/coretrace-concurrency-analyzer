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

int main(int argc, char **argv)
{
    int i = 0;
    if (argc > 1) goto bump;
    goto check;
bump:
    ++i;
check:
    if (i < 2) goto bump;
    pthread_create(&other.spare, NULL, idle, NULL);
    int seen = 0;
    for (int round = 0; round < 1; ++round)
        seen += run();
    return seen;
}
