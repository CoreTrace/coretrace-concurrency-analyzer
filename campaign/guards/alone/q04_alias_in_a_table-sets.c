// Truth: 1
#include <pthread.h>
struct Task { int count; pthread_t thread; };
static struct Task task;
static pthread_t spare;
static int shared, picked;
static void* idle(void* x) { return x; }
static void change(void) { task.thread = spare; }
static void change_too(void) __attribute__((alias("change")));
static void (*const steps[1])(void) = {change_too};
static void* writer(void* x) { steps[picked](); shared += 1; return x; }
int main(void)
{
    pthread_create(&spare, 0, idle, 0); pthread_create(&task.thread, 0, writer, 0);
    pthread_join(task.thread, 0); pthread_join(spare, 0); return shared;
}
