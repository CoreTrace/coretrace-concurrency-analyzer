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
struct halves { uint32_t low, high; };
union parts { struct task* whole; struct halves part; };
static struct { int kind; union parts parts; } messages[4];
static void put(struct task* one)
{
    union parts from; from.whole = one; messages[2].kind = 1; messages[2].parts.part.low = from.part.low; messages[2].parts.part.high = from.part.high;
}
static struct task* take(void)
{
    for (int i = 0; i < 4; ++i) if (messages[i].kind == 1) return messages[i].parts.whole;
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
