// Truth: 0/0
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
struct Task { int count; char text[16]; char other[16]; };
static struct Task task;
static void show(struct Task* one) { char copy[16]; strcpy(copy, one->text); puts(copy); }
static void* work(void* argument)
{
    struct Task* mine = argument;
    (void)show; char copy[16]; strcpy(copy, mine->text); puts(copy);
    return NULL;
}
int main(void)
{
    
    pthread_t thread;
    pthread_create(&thread, NULL, work, &task);
    char copy[16]; strcpy(copy, task.text); puts(copy);
    pthread_join(thread, NULL);
    return 0;
}
