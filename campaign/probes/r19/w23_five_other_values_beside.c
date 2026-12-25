// Truth: run runs 1 time(s) at most over every input.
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
    (void)argv;
    pthread_create(&other.spare, NULL, idle, NULL);
    int n = argc + 255;
    int noise = argc;
    noise += argc;
    if (noise > 2)
        noise += 2;
    if (noise > 3)
        noise += 3;
    if (noise > 4)
        noise += 4;
    if (noise > 5)
        noise += 5;
    if (noise > 6)
        noise += 6;
    int seen = 0;
    int inner = 0;
    for (int outer = 0; outer < 3; ++outer)
        for (; inner < 1; ++inner)
        {
            seen += run();
            if (n > 1)
            {
                if (n > 1)
                    continue;
                break;
            }
        }
    return seen;
}
