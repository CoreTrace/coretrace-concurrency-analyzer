// Truth: one race (main's read, the writer runs past the join of idle); the writer never joined.
#include <pthread.h>
#include <stddef.h>

struct Task
{
    int value;
    pthread_t thread;
    struct Task* self;
};

static int shared;
static pthread_t spare;
static struct Task first;
static struct Task second;

static void* idle(void* argument)
{
    (void)argument;
    return NULL;
}

static void* writer(void* argument)
{
    (void)argument;
    shared += 1;
    return NULL;
}

static void start(struct Task* task)
{
    pthread_create(&task->thread, NULL, writer, task);
}

static void replace(struct Task* task)
{
    task->self->thread = spare;
}

int main(void)
{
    first.self = &first;
    second.self = &first;
    pthread_create(&spare, NULL, idle, NULL);
    start(&first);
    replace(&second);
    pthread_join(first.thread, NULL);
    return shared;
}
