// The usual error handling: setjmp before, no longjmp while a writer runs unjoined.
// Truth: no race, no missing join.
#include <pthread.h>
#include <setjmp.h>
#include <stddef.h>
static jmp_buf env;
static int shared;
static void* writer(void* a) { (void)a; shared += 1; return NULL; }
int main(void)
{
    pthread_t handle;
    if (setjmp(env) != 0)
        return 1;
    if (pthread_create(&handle, NULL, writer, NULL) != 0)
        longjmp(env, 1);
    pthread_join(handle, NULL);
    shared += 1;
    return shared;
}
