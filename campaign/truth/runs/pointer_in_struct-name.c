// Truth: 1/1
#include <pthread.h>
#include <signal.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
typedef struct Task { long count; pthread_t thread; } Task;
static Task task;
static int shared;
static pthread_t spare;
static void act(Task* one);
static void run(void) { act(&task); } struct Hooks { void (*first)(void); }; static struct Hooks hooks;
static void act(Task* one) { one->thread = spare; }
static void* idle(void* argument) { return argument; }
static void* writer(void* argument)
{
    (void)argument;
    hooks.first();
    shared += 1;
    return 0;
}
int main(void)
{
    hooks.first = run;
    pthread_create(&spare, 0, idle, 0);
    pthread_create(&task.thread, 0, writer, 0);
    pthread_join(task.thread, 0);
    pthread_join(spare, 0);
    return shared;
}
