// main starts through longjmp twice: the first writer's handle is replaced in the second run.
// As narrow.c, with a longjmp for the loop. Truth: the second run is a real replacement.
#include <pthread.h>
#include <setjmp.h>
#include <stddef.h>
static jmp_buf env;
static int shared;
static pthread_t task, other;
static int first = 1;
static void* idle(void* argument) { (void)argument; return NULL; }
static void* writer(void* argument)
{
    pthread_t* own = argument;
    if (own != NULL)
        pthread_create(own, NULL, idle, NULL);
    shared += 1;
    return NULL;
}
static void start(void)
{
    pthread_create(&task, NULL, writer, first ? (void*)&other : (void*)&task);
    first = 0;
}
int main(void)
{
    volatile int rounds = 0;
    setjmp(env);
    start();
    if (++rounds < 2)
        longjmp(env, 1);
    pthread_join(task, NULL);
    shared += 1;
    return 0;
}
