// Truth with no argument: the thread is joined: none.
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
    union { int all; unsigned char low; } n; n.all = argc + 256;
    if (n.low < 9)
        pthread_create(&thread, NULL, writer, NULL);
    if (n.low < 9)
        pthread_join(thread, NULL);
    shared += 1;
    return shared;
}
