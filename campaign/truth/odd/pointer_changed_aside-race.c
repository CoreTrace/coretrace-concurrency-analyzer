// Truth: 1/1
#include <pthread.h>
#include <stdatomic.h>
#include <stddef.h>
struct task { int count; pthread_t thread; };
static struct task task;
static int shared;
static pthread_t spare;
static struct task *first, *second;
static struct task** where = &first;
static struct task*** const alias = &where;
static void* idle(void* argument) { return argument; }
static void* writer(void* argument)
{
    second->thread = spare;
    shared += 1;
    return argument;
}
int main(void)
{
    *alias = &second;
    *where = &task;
    pthread_create(&spare, NULL, idle, NULL);
    pthread_create(&task.thread, NULL, writer, NULL);
    pthread_join(task.thread, NULL);
    pthread_join(spare, NULL);
    return shared;
}
