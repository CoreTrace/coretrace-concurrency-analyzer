// add raises a field of its own copy: nothing is shared. Expected: nothing.
#include <pthread.h>
#include <stddef.h>

struct Counted
{
    long cells[8];
};

static struct Counted counted;

static void add(struct Counted copy)
{
    copy.cells[0] += 1;
}

static void* writer(void* argument)
{
    (void)argument;
    add(counted);
    return NULL;
}

int main(void)
{
    pthread_t first;
    pthread_t second;
    pthread_create(&first, NULL, writer, NULL);
    pthread_create(&second, NULL, writer, NULL);
    pthread_join(first, NULL);
    pthread_join(second, NULL);
    return 0;
}
