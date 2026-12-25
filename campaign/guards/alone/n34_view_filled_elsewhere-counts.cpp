// Truth: 0
#include <algorithm>
#include <pthread.h>
#include <span>
struct Task { int count = 0; pthread_t thread{}; };
static Task task;
static std::span<Task*> view;
static pthread_t spare;
static int shared;
static Task* own[2];
static void* idle(void* x) { return x; }
static void* writer(void* x) { own[0]->count = 1; shared += 1; return x; }
int main()
{
    view = std::span<Task*>(own);
    std::fill(view.begin(), view.end(), &task);
    pthread_create(&spare, nullptr, idle, nullptr); pthread_create(&task.thread, nullptr, writer, nullptr);
    pthread_join(task.thread, nullptr); pthread_join(spare, nullptr); return shared;
}
