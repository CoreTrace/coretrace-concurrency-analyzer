// Truth: 1/0
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
struct Task { int count; char text[16]; char other[16]; };
static struct Task task;
static void show(struct Task* one) { snprintf(one->text, sizeof one->text, "%d", 3); }
static void* work(void* argument)
{
    struct Task* mine = argument;
    (void)show; snprintf(mine->text, sizeof mine->text, "%d", 3);
    return NULL;
}
int main(void)
{
    
    pthread_t thread;
    pthread_create(&thread, NULL, work, &task);
    puts(task.text);
    pthread_join(thread, NULL);
    return 0;
}
