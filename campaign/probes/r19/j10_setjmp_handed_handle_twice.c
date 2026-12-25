// start(handle) is handed the caller's handle; run comes back by longjmp and starts a second
// writer into the same handle: the first is lost.
// Truth: 1 race writer/writer, 1 race main/writer, 1 missing join.
#include <pthread.h>
#include <setjmp.h>
#include <stddef.h>
static jmp_buf env;
static int shared;
static void* writer(void* a) { (void)a; shared += 1; return NULL; }
static void start(pthread_t* handle) { pthread_create(handle, NULL, writer, NULL); }
int main(void)
{
    pthread_t handle;
    volatile int rounds = 0;
    setjmp(env);
    start(&handle);
    if (++rounds < 2)
        longjmp(env, 1);
    pthread_join(handle, NULL);
    return shared;
}
