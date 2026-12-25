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
struct array { struct task** items; int count, room; };
static struct array array;
static void put(struct task* one)
{
    if (array.count == array.room) { array.room += 4; array.items = realloc(array.items, (size_t)array.room * sizeof *array.items); } array.items[array.count++] = one;
}
static struct task* take(void)
{
    return array.count == 0 ? NULL : array.items[--array.count];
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
