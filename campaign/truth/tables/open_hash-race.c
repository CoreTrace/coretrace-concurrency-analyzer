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
struct entry { unsigned key; struct task* task; };
static struct entry entries[8];
static void put(struct task* one)
{
    unsigned at = 5 % 8; while (entries[at].key != 0) at = (at + 1) % 8; entries[at].key = 5; entries[at].task = one;
}
static struct task* take(void)
{
    unsigned at = 5 % 8; while (entries[at].key != 0 && entries[at].key != 5) at = (at + 1) % 8;
    return entries[at].key == 5 ? entries[at].task : NULL;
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
