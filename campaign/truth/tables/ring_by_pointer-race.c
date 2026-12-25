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
struct ring { struct task* items[8]; int head; int tail; };
static struct ring ring;
static void push(struct ring* to, struct task* one) { to->items[to->tail++ % 8] = one; }
static struct task* pop(struct ring* from) { return from->head == from->tail ? NULL : from->items[from->head++ % 8]; }
static void put(struct task* one)
{
    push(&ring, one);
}
static struct task* take(void)
{
    return pop(&ring);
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
