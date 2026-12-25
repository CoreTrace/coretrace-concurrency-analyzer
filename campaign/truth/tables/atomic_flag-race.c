// Truth: 1/1
#include <pthread.h>
#include <stdatomic.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
struct task { struct task* next; int number; int count; pthread_t thread; };
static struct task task;
static int shared;
static pthread_t spare;
struct slot { _Atomic int used; struct task* task; };
static struct slot slots[4];
static void put(struct task* one)
{
    for (int i = 0; i < 4; ++i) { int none = 0; if (atomic_compare_exchange_strong(&slots[i].used, &none, 1)) { slots[i].task = one; return; } }
}
static struct task* take(void)
{
    for (int i = 0; i < 4; ++i) if (atomic_exchange(&slots[i].used, 0) == 1) return slots[i].task;
    return NULL;
}
static void* idle(void* argument) { return argument; }
static void* writer(void* argument)
{
    struct task* one = take();
    if (one != NULL)
        one->thread = spare;
    shared += 1;
    return argument;
}
int main(void)
{
    put(&task);
    pthread_create(&spare, NULL, idle, NULL);
    pthread_create(&task.thread, NULL, writer, NULL);
    pthread_join(task.thread, NULL);
    pthread_join(spare, NULL);
    return shared;
}
