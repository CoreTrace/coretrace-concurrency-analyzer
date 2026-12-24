// Truth: 0/0
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
struct Task { int count; const char* name; char* text; FILE* log; int* target; pthread_t thread; };
static int shared;
static size_t length;
static struct Task task;
static void* work(void* argument)
{
    struct Task* mine = argument;
    (void)mine;
    char bytes[8]; int file = open(mine->name, 0); if (file >= 0) { mine->count = (int)read(file, bytes, sizeof bytes); close(file); }
    shared += 1;
    return NULL;
}

int main(void)
{
    
    static char text[8] = "text";
    task.name = "writer";
    task.text = text;
    task.log = stdout;
    pthread_create(&task.thread, NULL, work, &task);
    pthread_join(task.thread, NULL);
    return shared;
}
