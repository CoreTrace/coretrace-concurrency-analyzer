// A thread started and joined on the same flag, in a function calling setjmp.
// Truth: no race; the flag is a parameter, never written.
#include <pthread.h>
#include <setjmp.h>
#include <stddef.h>
static jmp_buf env;
static int shared;
static void* writer(void* a) { (void)a; shared += 1; return NULL; }
int main(int argc, char** argv)
{
    (void)argv;
    pthread_t handle;
    if (setjmp(env) != 0)
        return 1;
    if (argc > 1)
        pthread_create(&handle, NULL, writer, NULL);
    if (argc > 1)
        pthread_join(handle, NULL);
    shared += 1;
    return shared;
}
