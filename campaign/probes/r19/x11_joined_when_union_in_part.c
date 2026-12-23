// Truth with no argument: the thread is left running: one race, one missing join.
#include <pthread.h>
#include <stddef.h>

static int shared;

static void* writer(void* argument)
{
    (void)argument;
    shared += 1;
    return NULL;
}

int main(int argc, char** argv)
{
    (void)argv;
    pthread_t thread;
    union { int all; unsigned char low; } n; n.all = argc + 255;
    if (n.all > 1)
        pthread_create(&thread, NULL, writer, NULL);
    if (n.low > 1)
        pthread_join(thread, NULL);
    shared += 1;
    return shared;
}
