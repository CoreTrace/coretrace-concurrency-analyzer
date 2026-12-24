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
struct item { int key; struct task* task; };
static struct item items[4];
static int compare(const void* one, const void* other) { return ((const struct item*)one)->key - ((const struct item*)other)->key; }
static void put(struct task* one)
{
    items[3].key = 1; items[3].task = one; qsort(items, 4, sizeof *items, compare);
}
static struct task* take(void)
{
    const struct item key = {1, NULL}; struct item* found = bsearch(&key, items, 4, sizeof *items, compare); return found != NULL ? found->task : NULL;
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
