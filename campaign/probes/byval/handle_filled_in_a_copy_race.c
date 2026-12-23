// start fills the handle of its own copy: main joins idle, not the writer. Expected: main's read races with
// the writer, and the writer is never joined.
#include <pthread.h>
#include <stddef.h>

struct Holder
{
    pthread_t thread;
    long pad[4];
};

static struct Holder holder;
static int shared;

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

static void start(struct Holder copy)
{
    pthread_create(&copy.thread, NULL, writer, NULL);
}

int main(void)
{
    pthread_create(&holder.thread, NULL, idle, NULL);
    start(holder);
    pthread_join(holder.thread, NULL);
    return shared;
}
