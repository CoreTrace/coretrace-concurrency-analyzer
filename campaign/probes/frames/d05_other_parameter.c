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

static void serve(struct Task* task, struct Task* other, int start)
{
    if (!start)
        other->thread = spare;
    if (start)
        pthread_create(&task->thread, NULL, writer, task);
}

int main(void)
{
    first.self = &first;
    second.self = &first;
    pthread_create(&spare, NULL, idle, NULL);
    serve(&first, &second, 1);
    serve(&second, &first, 0);
    pthread_join(first.thread, NULL);
    return shared;
}
