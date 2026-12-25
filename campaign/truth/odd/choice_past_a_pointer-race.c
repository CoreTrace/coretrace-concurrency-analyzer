// Truth: 1/1
#include <pthread.h>
#include <stdatomic.h>
#include <stddef.h>
struct task { struct task* next; int count; pthread_t unused; pthread_t thread; };
static struct task task;
static int shared;
static pthread_t spare;

static void* idle(void* argument) { return argument; }
static void* writer(void* argument)
{
    struct task* one = argument;
    pthread_t* at = one->count ? &one->unused : &one->next->thread;
    *at = spare;
    shared += 1;
    return argument;
}
int main(void)
{
    task.next = &task;
    pthread_create(&spare, NULL, idle, NULL);
    pthread_create(&task.thread, NULL, writer, &task);
    pthread_join(task.thread, NULL);
    pthread_join(spare, NULL);
    return shared;
}
