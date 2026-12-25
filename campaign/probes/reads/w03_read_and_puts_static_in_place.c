// Truth: 1/0
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
struct Task { int count; char text[16]; char other[16]; };
static struct Task task;
static void show(struct Task* one) { if (read(0, one->text, sizeof one->text) < 0) puts("no"); }
static void* work(void* argument)
{
    struct Task* mine = argument;
    (void)show; if (read(0, mine->text, sizeof mine->text) < 0) puts("no");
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
