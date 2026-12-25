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
struct ring { pthread_mutex_t lock; pthread_cond_t ready; struct task* items[8]; unsigned head, count; };
static struct ring ring = {PTHREAD_MUTEX_INITIALIZER, PTHREAD_COND_INITIALIZER, {0}, 0, 0};
static void put(struct task* one)
{
    pthread_mutex_lock(&ring.lock); ring.items[(ring.head + ring.count) % 8] = one; ++ring.count; pthread_cond_signal(&ring.ready); pthread_mutex_unlock(&ring.lock);
}
static struct task* take(void)
{
    pthread_mutex_lock(&ring.lock); while (ring.count == 0) pthread_cond_wait(&ring.ready, &ring.lock);
    struct task* one = ring.items[ring.head]; ring.head = (ring.head + 1) % 8; --ring.count; pthread_mutex_unlock(&ring.lock); return one;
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
