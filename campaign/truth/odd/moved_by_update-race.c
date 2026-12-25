// Truth: 1/1
#include <pthread.h>
#include <stdatomic.h>
#include <stddef.h>
struct task { int count; pthread_t thread; };
static struct task tasks[2];
static int shared;
static pthread_t spare;
static _Atomic(struct task*) next = tasks;
static void* idle(void* argument) { return argument; }
static void* writer(void* argument)
{
    struct task* one = atomic_load(&next);
    one->thread = spare;
    shared += 1;
    return argument;
}
int main(void)
{
    atomic_fetch_add(&next, 1);
    pthread_create(&spare, NULL, idle, NULL);
    pthread_create(&tasks[1].thread, NULL, writer, NULL);
    pthread_join(tasks[1].thread, NULL);
    pthread_join(spare, NULL);
    return shared;
}
