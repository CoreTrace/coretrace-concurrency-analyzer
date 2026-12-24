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
static _Atomic uint32_t low, high;
static void put(struct task* one)
{
    atomic_store(&low, (uint32_t)(uintptr_t)one); atomic_store(&high, (uint32_t)((uintptr_t)one >> 32));
}
static struct task* take(void)
{
    return (struct task*)(((uintptr_t)atomic_load(&high) << 32) | atomic_load(&low));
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
