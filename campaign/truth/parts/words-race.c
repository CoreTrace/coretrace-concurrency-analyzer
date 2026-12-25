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
struct message { int kind; int words[2]; };
static struct message messages[4];
static void put(struct task* one)
{
    messages[1].kind = 1; memcpy(messages[1].words, &one, sizeof one);
}
static struct task* take(void)
{
    int words[2] = {0, 0}; struct task* one = NULL; for (int i = 0; i < 4; ++i) if (messages[i].kind == 1) { words[0] = messages[i].words[0]; words[1] = messages[i].words[1]; }
    memcpy(&one, words, sizeof one); return one;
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
