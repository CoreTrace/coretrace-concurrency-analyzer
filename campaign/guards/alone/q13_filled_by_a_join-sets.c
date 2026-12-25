// Truth: 1
#include <pthread.h>
struct Task { int count; pthread_t thread; };
static struct Task task;
static pthread_t spare;
static int shared;

static void* idle(void* x) { return x; }
static void relay(struct Task* one) { pthread_join(spare, (void**)&one->thread); }
static void run(void (*step)(struct Task*), struct Task* one) { step(one); }
static void* writer(void* x) { run(relay, &task); shared += 1; return 0; }
int main(void)
{
    pthread_create(&spare, 0, idle, 0); pthread_create(&task.thread, 0, writer, 0);
    pthread_join(task.thread, 0);  return shared;
}
