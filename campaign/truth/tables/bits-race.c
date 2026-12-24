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
static struct task* items[32];
static unsigned mask;
static void put(struct task* one)
{
    for (unsigned i = 0; i < 32; ++i) if ((mask & (1u << i)) == 0) { mask |= 1u << i; items[i] = one; return; }
}
static struct task* take(void)
{
    for (unsigned i = 0; i < 32; ++i) if ((mask & (1u << i)) != 0) return items[i];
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
