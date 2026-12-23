// One creation in a loop each value of n leaves after one run: three writers in all, joined once.
// Truth: writer/writer and main/writer races, 1 missing join.
#include <pthread.h>
#include <setjmp.h>
#include <stddef.h>
static jmp_buf env;
static int shared;
static void* writer(void* a) { (void)a; shared += 1; return NULL; }
int main(void)
{
    pthread_t handle;
    int n = setjmp(env);
    for (int round = 0; round < 3; ++round)
    {
        pthread_create(&handle, NULL, writer, NULL);
        if (n == 0)
            break;
        if (n == 0)
            continue;
        break;
    }
    if (n < 2)
        longjmp(env, n + 1);
    pthread_join(handle, NULL);
    return shared;
}
