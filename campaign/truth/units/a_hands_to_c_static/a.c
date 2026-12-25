// Truth: 1
#include <pthread.h>
#include <stddef.h>
struct Task { int count; pthread_t thread; struct Task* next; };
void report(void);
void keep(struct Task* one);
static struct Task task;
void enroll(struct Task* one);
static int shared;
static void* writer(void* argument)
{
    (void)argument;
    report();
    shared += 1;
    return NULL;
}
int main(void)
{
    enroll(&task);
    pthread_create(&task.thread, NULL, writer, NULL);
    pthread_join(task.thread, NULL);
    return shared;
}
