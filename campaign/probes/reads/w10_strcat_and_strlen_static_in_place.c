// Truth: 1/0
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
struct Task { int count; char text[16]; char other[16]; };
static struct Task task;
static void show(struct Task* one) { strcat(one->text, "a"); }
static void* work(void* argument)
{
    struct Task* mine = argument;
    (void)show; strcat(mine->text, "a");
    return NULL;
}
int main(void)
{
    
    pthread_t thread;
    pthread_create(&thread, NULL, work, &task);
    if (strlen(task.text) > 4) return 1;
    pthread_join(thread, NULL);
    return 0;
}
