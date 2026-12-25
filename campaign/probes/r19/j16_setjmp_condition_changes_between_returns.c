// As narrow.c: each return of setjmp gives n another value, and each value leaves the loop after
// one run of run: three runs in all. Truth: 3 races, 1 missing join.
#include <pthread.h>
#include <setjmp.h>
#include <stddef.h>

struct Task
{
    pthread_t thread;
    pthread_t spare;
    struct Task* self;
};

static jmp_buf env;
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

int main(void)
{
    pthread_create(&other.spare, NULL, idle, NULL);
    volatile int seen = 0;
    int n = setjmp(env);
    for (int round = 0; round < 3; ++round)
    {
        seen += run();
        if (n == 0)
            break;
        if (n == 0)
            continue;
        break;
    }
    if (n < 2)
        longjmp(env, n + 1);
    return seen;
}
