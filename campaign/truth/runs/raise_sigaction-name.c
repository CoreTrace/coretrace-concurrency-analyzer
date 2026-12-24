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
static void run(int number) { (void)number; act(&task); }
static void act(Task* one) { one->thread = spare; }
static void* idle(void* argument) { return argument; }
static void* writer(void* argument)
{
    (void)argument;
    raise(SIGUSR1);
    shared += 1;
    return 0;
}
int main(void)
{
    struct sigaction how; memset(&how, 0, sizeof how); how.sa_handler = run; sigaction(SIGUSR1, &how, 0);
    pthread_create(&spare, 0, idle, 0);
    pthread_create(&task.thread, 0, writer, 0);
    pthread_join(task.thread, 0);
    pthread_join(spare, 0);
    return shared;
}
