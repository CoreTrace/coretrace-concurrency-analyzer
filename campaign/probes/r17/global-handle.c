#include <pthread.h>
#include <stddef.h>

static int shared;
static pthread_t handle;

static void* writer(void* argument)
{
    (void)argument;
    shared += 1;
    return NULL;
}

static void start(int count)
{
    int i = 0;
    if (count > 1) goto bump;
    goto check;
bump:
    ++i;
check:
    if (i < 2) goto bump;
    pthread_create(&handle, NULL, writer, NULL);
}

int main(int argc, char **argv)
{
    (void)argv;
    start(argc);
    pthread_join(handle, NULL);
    return shared;
}
