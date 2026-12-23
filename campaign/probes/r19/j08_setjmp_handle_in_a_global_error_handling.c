// run starts one writer into a global handle after a setjmp used for errors; main joins it.
// Truth: no race, no missing join.
#include <pthread.h>
#include <setjmp.h>
#include <stddef.h>
static jmp_buf env;
static int shared;
static pthread_t task;
static void* writer(void* a) { (void)a; shared += 1; return NULL; }
static int run(void)
{
    if (setjmp(env) != 0)
        return 1;
    pthread_create(&task, NULL, writer, NULL);
    return 0;
}
int main(void)
{
    if (run() != 0)
        return 1;
    pthread_join(task, NULL);
    shared += 1;
    return shared;
}
