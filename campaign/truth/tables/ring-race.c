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
struct ring { struct task* items[8]; int head; int tail; int count; };
static struct ring ring;
static void put(struct task* one)
{
    ring.items[ring.tail] = one; ring.tail = (ring.tail + 1) % 8; ++ring.count;
}
static struct task* take(void)
{
    if (ring.count == 0) return NULL;
    struct task* one = ring.items[ring.head]; ring.head = (ring.head + 1) % 8; --ring.count; return one;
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
