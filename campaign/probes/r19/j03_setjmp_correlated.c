// the flag is read before and after a longjmp that changes the slot: volatile, so defined.
#include <pthread.h>
#include <setjmp.h>
#include <stddef.h>
static jmp_buf env;
static int shared;
static void* writer(void* a) { (void)a; shared += 1; return NULL; }
static int again(void);
static int again(void) { return 0; }
int main(void)
{
    pthread_t handle;
    int n = setjmp(env);
    if (n == 0)
        pthread_create(&handle, NULL, writer, NULL);
    if (n == 0)
        longjmp(env, 1);
    if (n == 0)
        pthread_join(handle, NULL);
    shared += 1;
    return again();
}
