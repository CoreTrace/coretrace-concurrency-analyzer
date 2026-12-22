// run() harness: start runs three times through longjmp.
#include <pthread.h>
#include <setjmp.h>
#include <stddef.h>
static jmp_buf env;
static int shared;
static pthread_t task;
static void* idle(void* a) { (void)a; return NULL; }
static void* writer(void* a) { pthread_t* own = a; pthread_create(own, NULL, idle, NULL); shared += 1; return NULL; }
static void start(void) { pthread_create(&task, NULL, writer, &task); }
static void run(void)
{
    int n = setjmp(env);
    start();
    if (n < 2)
        longjmp(env, n + 1);
}
int main(void)
{
    run();
    pthread_join(task, NULL);
    shared += 1;
    return 0;
}
