#include <pthread.h>
#include <stddef.h>
#include <stdlib.h>

struct Task { int value; pthread_t thread; pthread_t spare; struct Task* self; };

static int shared;
static struct Task* registry;

static void* idle(void* argument) { (void)argument; return NULL; }
static void* run(void* argument) { (void)argument; return NULL; }
static void* rewriting(void* argument)
{
    struct Task* task = argument;
    task->thread = task->spare;
    shared += 1;
    return NULL;
}
static void* valuing(void* argument)
{
    struct Task* task = argument;
    task->value = 1;
    shared += 1;
    return NULL;
}
static void* publishing(void* argument) { registry = argument; return NULL; }

static void restart(struct Task* task, struct Task* other, int depth)
{
    if (depth > 0)
    {
        restart(task, task, depth - 1);
        return;
    }
    pthread_join(task->thread, NULL);
    pthread_create(&task->thread, NULL, rewriting, other);
}

int main(int argc, char** argv)
{
    (void)argc;
    (void)argv;
    struct Task task = {0};
    struct Task other = {0};
    (void)other;
    pthread_create(&task.spare, NULL, idle, NULL);
    pthread_create(&task.thread, NULL, run, &task);
    restart(&task, &other, 1);
    pthread_join(task.thread, NULL);
    int seen = shared; /* after-join */
    pthread_join(task.spare, NULL);
    return seen;
}
