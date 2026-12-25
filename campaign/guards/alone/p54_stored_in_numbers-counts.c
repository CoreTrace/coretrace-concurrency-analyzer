// Truth: 0
#include <pthread.h>
#include <string.h>
struct Task { int count; pthread_t thread; };
static struct Task task;
static struct { long before; struct Task* one; int parts[4]; } box;
static pthread_t spare;
static int shared, picked;
static void* idle(void* x) { return x; }
static void* writer(void* x)
{
    
    box.one->count = box.parts[picked];
    shared += 1; return x;
}
int main(void)
{
    box.one = &task;
    pthread_create(&spare, 0, idle, 0); pthread_create(&task.thread, 0, writer, 0);
    pthread_join(task.thread, 0); pthread_join(spare, 0); return shared;
}
