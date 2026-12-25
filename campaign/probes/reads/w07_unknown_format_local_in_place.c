// Truth: 1/0
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
struct Task { int count; char text[16]; char other[16]; };

static void show(struct Task* one) { printf(getenv("FORMAT"), &one->count); }
static void* work(void* argument)
{
    struct Task* mine = argument;
    (void)show; printf(getenv("FORMAT"), &mine->count);
    return NULL;
}
int main(void)
{
    struct Task task = {0};
    pthread_t thread;
    pthread_create(&thread, NULL, work, &task);
    printf("%d\n", task.count);
    pthread_join(thread, NULL);
    return 0;
}
