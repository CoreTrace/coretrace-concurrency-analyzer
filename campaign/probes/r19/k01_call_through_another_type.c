// start is called through a type whose parameter is narrower: undefined, but the analyzer must
// not fold values of different types together.
#include <pthread.h>
#include <stddef.h>
static int shared;
static pthread_t task;
static void* idle(void* a) { (void)a; return NULL; }
static void* writer(void* a) { pthread_t* own = a; pthread_create(own, NULL, idle, NULL); shared += 1; return NULL; }
static void start(void) { pthread_create(&task, NULL, writer, &task); }
static void run(long count)
{
    for (int round = 0; round < 3; ++round)
    {
        if (count > 1)
            break;
        start();
    }
}
int main(void)
{
    ((void (*)(int))run)(2);
    pthread_join(task, NULL);
    shared += 1;
    return 0;
}
