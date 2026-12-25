// Truth: 0
#include <pthread.h>
struct Task { int count; pthread_t thread; };
static struct Task task;
static struct context { long before; struct Task* one; struct { int key; int value; } values[4]; } context;
static pthread_t spare;
static int shared, picked;
static void* idle(void* x) { return x; }
static void* writer(void* x) { context.one->count = context.values[picked].value; shared += context.values[picked].value; return x; }
int main(void)
{
    context.one = &task;
    pthread_create(&spare, 0, idle, 0); pthread_create(&task.thread, 0, writer, 0);
    pthread_join(task.thread, 0); pthread_join(spare, 0); return shared;
}
