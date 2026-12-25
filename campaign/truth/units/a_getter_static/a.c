// Truth: 1
#include <pthread.h>
#include <stddef.h>
struct Task { int count; pthread_t thread; struct Task* next; };
void report(void);
void keep(struct Task* one);
static struct Task task;
struct Task* get(void);
struct Task* get(void) { return &task; }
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
    pthread_create(&task.thread, NULL, writer, NULL);
    pthread_join(task.thread, NULL);
    return shared;
}
