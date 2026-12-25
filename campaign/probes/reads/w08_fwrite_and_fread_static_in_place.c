// Truth: 1/0
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
struct Task { int count; char text[16]; char other[16]; };
static struct Task task;
static void show(struct Task* one) { fwrite(one->text, 1, 4, stdout); }
static void* work(void* argument)
{
    struct Task* mine = argument;
    (void)show; fwrite(mine->text, 1, 4, stdout);
    return NULL;
}
int main(void)
{
    
    pthread_t thread;
    pthread_create(&thread, NULL, work, &task);
    if (fread(task.text, 1, 4, stdin) == 0) return 1;
    pthread_join(thread, NULL);
    return 0;
}
