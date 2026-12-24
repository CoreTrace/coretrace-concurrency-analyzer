// Truth: 1/?
#include <pthread.h>
#include <stdlib.h>
struct Task { int count; pthread_t thread; struct Task* self; };
static int shared;
static pthread_t spare;
static struct Task* now;
static struct Task task;
static void* idle(void* argument) { return argument; }
static void* writer(void* argument) { (void)argument; shared += 1; return NULL; }
static void put(struct Task* one) { one->thread = pthread_self(); }
static void* other(void* argument) { (void)argument; ((struct Task*)argument)->self->thread = pthread_self(); return NULL; }
int main(void)
{
    
    pthread_t second;
    pthread_create(&spare, NULL, idle, NULL);
    task.self = &task;
    pthread_create(&task.thread, NULL, writer, NULL);
    pthread_create(&second, NULL, other, &task);
    pthread_join(second, NULL);
    pthread_join(task.thread, NULL);
    return shared;
}
