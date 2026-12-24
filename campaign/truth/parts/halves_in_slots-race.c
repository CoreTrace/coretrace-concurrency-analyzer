// Truth: 1/1
#include <pthread.h>
#include <stdarg.h>
#include <stdatomic.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>
struct task { int count; pthread_t thread; };
static struct task task;
static int shared;
static pthread_t spare;
struct slot { int used; union { struct task* whole; struct { uint32_t low, high; } part; } as; };
static struct slot slots[4];
static void put(struct task* one)
{
    slots[1].used = 1; slots[1].as.whole = one;
}
static struct task* take(void)
{
    struct slot to; for (int i = 0; i < 4; ++i) if (slots[i].used) { to.as.part.low = slots[i].as.part.low; to.as.part.high = slots[i].as.part.high; return to.as.whole; }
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
