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
    int n = argc + 256;
    if (*(unsigned char*)&n < 9)
        pthread_create(&thread, NULL, writer, NULL);
    if (*(unsigned char*)&n < 9)
        pthread_join(thread, NULL);
    shared += 1;
    return shared;
}
