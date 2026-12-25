// The first pass reads 256 and starts; longjmp comes back, the second reads 0 and never joins.
// Truth: one race.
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

int main(void)
{
    (void)setjmp(env);
    int n = value;
    if (n > 1)
        pthread_create(&handle, NULL, writer, NULL);
    value = 0;
    if (n > 1)
        longjmp(env, 1);
    shared += 1;
    return shared;
}
