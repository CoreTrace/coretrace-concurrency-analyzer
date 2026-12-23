// start fills the handle of its own copy, which main's join does not name. Expected: main's read races with the
// writer, never joined.
#include <pthread.h>
#include <stddef.h>

struct Holder
{
    long pad[4];
    pthread_t thread;
};

static struct Holder holder;
static int shared;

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
    start(holder);
    if (holder.thread)
        pthread_join(holder.thread, NULL);
    return shared;
}
