// n is 256: started, never joined. Truth: one race, one missing join.
#include <pthread.h>
#include <stddef.h>

static pthread_t handle;
static int shared;

static void* writer(void* argument)
{
    (void)argument;
    shared += 1;
    return NULL;
}

static void start(void)
{
    pthread_create(&handle, NULL, writer, NULL);
}

static void stop(void)
{
    pthread_join(handle, NULL);
}

int main(int argc, char** argv)
{
    (void)argv;
    int n = argc + 255;
    union { int all; unsigned char low; } whole = {.all = n};
    if (whole.all > 1)
        start();
    if (whole.low > 1)
        stop();
    shared += 1;
    return shared;
}
