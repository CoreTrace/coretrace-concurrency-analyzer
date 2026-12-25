// Truth: 1
#include <pthread.h>
struct Task { int count; pthread_t thread; };
struct Task task;
static pthread_t spare;
static int shared;
#define IGNORED ((void (*)(int))1)
static void change(int x) { if (x) task.thread = spare; }
static void* idle(void* x) { return x; }
static void run(void (*step)(int), int value) { if (step != IGNORED) step(value); }
static void* writer(void* x) { run(IGNORED, 1); run(change, 1); shared += 1; return x; }
int main(void) { pthread_create(&spare, 0, idle, 0); pthread_create(&task.thread, 0, writer, 0); pthread_join(task.thread, 0); pthread_join(spare, 0); return shared; }
