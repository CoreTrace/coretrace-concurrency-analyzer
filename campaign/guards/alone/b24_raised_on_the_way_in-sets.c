// Truth: 1
// The second way in raises the counter past the value the test leaves on: the loop then goes on until left is 0.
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
    int seen = 0;
    int left = argc + 2;
    int i = 0;
    for (int again = 0; again < 2; ++again)
    {
        goto raise;
        while (i != 2)
        {
            seen += run();
            if (--left == 0)
                return seen;
        raise:
            ++i;
        }
    }
    return seen;
}
