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
struct item { int priority; struct task* task; };
static struct item heap[8];
static int size;
static void put(struct task* one)
{
    int at = size++; heap[at].priority = 3; heap[at].task = one; while (at > 0 && heap[(at - 1) / 2].priority > heap[at].priority) { struct item other = heap[at]; heap[at] = heap[(at - 1) / 2]; heap[(at - 1) / 2] = other; at = (at - 1) / 2; }
}
static struct task* take(void)
{
    return size == 0 ? NULL : heap[0].task;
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
