// main starts three writers into one handle, coming back by longjmp, and joins once.
// Truth: races writer/writer, and main's read against writers. One missing join.
#include <pthread.h>
#include <setjmp.h>
#include <stddef.h>
static jmp_buf env;
static int shared;
static pthread_t handle;
static void* writer(void* a) { (void)a; shared += 1; return NULL; }
int main(void)
{
    int n = setjmp(env);
    pthread_create(&handle, NULL, writer, NULL);
    if (n < 2)
        longjmp(env, n + 1);
    pthread_join(handle, NULL);
    return 0;
}
