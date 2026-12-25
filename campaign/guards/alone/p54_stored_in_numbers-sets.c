// Truth: 1
#include <pthread.h>
#include <string.h>
struct Task { int count; pthread_t thread; };
static struct Task task;
static struct { long before; int parts[4]; } box;
static pthread_t spare;
static int shared, picked;
static void* idle(void* x) { return x; }
static void* writer(void* x)
{
    int half[2]; struct Task* one;
    half[0] = box.parts[picked]; half[1] = box.parts[picked + 1];
    memcpy(&one, half, sizeof one); one->thread = spare; shared += 1; return x;
}
int main(void)
{
    *(struct Task**)&box.parts[0] = &task;
    pthread_create(&spare, 0, idle, 0); pthread_create(&task.thread, 0, writer, 0);
    pthread_join(task.thread, 0); pthread_join(spare, 0); return shared;
}
