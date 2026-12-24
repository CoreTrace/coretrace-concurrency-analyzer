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
static struct { unsigned char bytes[64]; unsigned head, tail; } queue;
static void push(const void* data, size_t size) { for (size_t i = 0; i < size; ++i) queue.bytes[queue.tail++ % 64] = ((const unsigned char*)data)[i]; }
static void pop(void* data, size_t size) { for (size_t i = 0; i < size; ++i) ((unsigned char*)data)[i] = queue.bytes[queue.head++ % 64]; }
static void put(struct task* one)
{
    push(&one, sizeof one);
}
static struct task* take(void)
{
    struct task* one = NULL; pop(&one, sizeof one); return one;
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
