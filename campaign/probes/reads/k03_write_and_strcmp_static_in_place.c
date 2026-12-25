// Truth: 0/0
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
struct Task { int count; char text[16]; char other[16]; };
static struct Task task;
static void show(struct Task* one) { if (write(1, one->text, 4) < 0) puts("no"); }
static void* work(void* argument)
{
    struct Task* mine = argument;
    (void)show; if (write(1, mine->text, 4) < 0) puts("no");
    return NULL;
}
int main(void)
{
    
    pthread_t thread;
    pthread_create(&thread, NULL, work, &task);
    if (strcmp(task.text, "a") == 0) puts("a");
    pthread_join(thread, NULL);
    return 0;
}
