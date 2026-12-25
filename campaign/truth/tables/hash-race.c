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
struct entry { unsigned key; struct task* task; struct entry* next; };
static struct entry* buckets[8];
static void put(struct task* one)
{
    struct entry* entry = malloc(sizeof *entry); entry->key = 5; entry->task = one; entry->next = buckets[5 % 8]; buckets[5 % 8] = entry;
}
static struct task* take(void)
{
    for (struct entry* entry = buckets[5 % 8]; entry != NULL; entry = entry->next) if (entry->key == 5) return entry->task;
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
