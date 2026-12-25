// Truth: 1
#include <pthread.h>
#include <string.h>
struct Task { int count; pthread_t thread; };
struct entry { long key; int first; int second; };
static struct Task task;
static union { struct entry entries[2]; struct Task* tasks[4]; } slots;
static pthread_t spare;
static int shared, picked;
static void* idle(void* x) { return x; }
static void* writer(void* x)
{
    int half[2]; struct Task* one;
    half[0] = slots.entries[picked].first; half[1] = slots.entries[picked].second;
    memcpy(&one, half, sizeof one); one->thread = spare; shared += 1; return x;
}
int main(void)
{
    slots.tasks[1] = &task;
    pthread_create(&spare, 0, idle, 0); pthread_create(&task.thread, 0, writer, 0);
    pthread_join(task.thread, 0); pthread_join(spare, 0); return shared;
}
