// As j12, the longjmp in a helper of main. Truth: 3 races, 1 missing join.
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

static int repeat(void)
{
    volatile int rounds = 0;
    volatile int seen = 0;
    setjmp(env);
    seen += run();
    if (++rounds < 3)
        longjmp(env, 1);
    return seen;
}
int main(void)
{
    pthread_create(&other.spare, NULL, idle, NULL);
    return repeat();
}
