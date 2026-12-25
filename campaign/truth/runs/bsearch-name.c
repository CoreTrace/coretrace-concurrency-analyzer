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
static int run(const void* a, const void* b) { act(&task); return *(const int*)a - *(const int*)b; }
static void act(Task* one) { one->thread = spare; }
static void* idle(void* argument) { return argument; }
static void* writer(void* argument)
{
    (void)argument;
    int values[2] = {1, 2}; int one = 1; (void)bsearch(&one, values, 2, sizeof values[0], run);
    shared += 1;
    return 0;
}
int main(void)
{
    
    pthread_create(&spare, 0, idle, 0);
    pthread_create(&task.thread, 0, writer, 0);
    pthread_join(task.thread, 0);
    pthread_join(spare, 0);
    return shared;
}
