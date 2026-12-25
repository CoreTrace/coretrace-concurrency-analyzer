// Truth: 1
#include <pthread.h>
struct Task { int count = 0; pthread_t thread{}; };
static Task task;
static pthread_t spare;
static int shared;
struct Guard { Task* held = nullptr; ~Guard() { held->thread = spare; } };
static void* idle(void* x) { return x; }
static void* writer(void* x) { thread_local Guard guard; guard.held = &task; shared += 1; return x; }
int main()
{
    pthread_create(&spare, nullptr, idle, nullptr); pthread_create(&task.thread, nullptr, writer, nullptr);
    pthread_join(task.thread, nullptr); pthread_join(spare, nullptr); return shared;
}
