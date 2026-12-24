// Truth: 0/0
#include <pthread.h>
#include <stdatomic.h>
#include <stddef.h>
struct task { int count; pthread_t thread; };
static struct task task;
static int shared;
static pthread_t spare;
static struct task *first, *second, *third;
static int number;
static struct task** pick(struct task** one, struct task** two) { return number > 1 ? two : one; }
static void* idle(void* argument) { return argument; }
static void* writer(void* argument)
{
    first->count = 1;
    shared += 1;
    return argument;
}
int main(void)
{
    *pick(pick(&first, &second), &third) = &task;
    pthread_create(&spare, NULL, idle, NULL);
    pthread_create(&task.thread, NULL, writer, NULL);
    pthread_join(task.thread, NULL);
    pthread_join(spare, NULL);
    return shared;
}
