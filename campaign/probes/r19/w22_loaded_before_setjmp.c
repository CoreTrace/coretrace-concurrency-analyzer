// The value is read before setjmp and never again: started and joined under one value.
// Truth: no race.
#include <pthread.h>
#include <setjmp.h>
#include <stddef.h>

static jmp_buf env;
static int value = 256;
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

int main(void)
{
    int n = value;
    if (setjmp(env) != 0)
        return 1;
    if (n > 1)
        start();
    if (n > 1)
        stop();
    shared += 1;
    return shared;
}
