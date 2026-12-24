// Truth: 1
#include <pthread.h>
#include <stdlib.h>
extern int turn(void);
struct Task { int count; const char* name; pthread_t thread; struct Task* self; pthread_t* where; };
static int shared;
static struct Task* saved;
static pthread_t* place;
static pthread_t spare;
static void* idle(void* argument) { (void)argument; return 0; }
static void* entry(void* argument)
{
    pthread_create(((struct Task*)argument)->where, 0, idle, 0);
    shared += 1;
    return 0;
}
static void start(struct Task* task)
{
    task->where = &task->thread;
    pthread_create(&task->thread, 0, entry, task);
}
static void stop(struct Task* task) { pthread_join(task->thread, 0); }
static struct Task one;
static void open(struct Task* task) { start(task); }
static void close_(struct Task* task) { stop(task); }
int main(void)
{
    open(&one);
    close_(&one);
    return shared;
}
