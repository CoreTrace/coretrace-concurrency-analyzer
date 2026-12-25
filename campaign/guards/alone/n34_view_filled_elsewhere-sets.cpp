// Truth: 1
#include <algorithm>
#include <pthread.h>
#include <span>
struct Task { int count = 0; pthread_t thread{}; };
static Task task;
static std::span<Task*> view;
static pthread_t spare;
static int shared;
void aim(std::span<Task*>* place);
void other();
static void* idle(void* x) { return x; }
static void* writer(void* x) { other(); shared += 1; return x; }
int main()
{
    aim(&view);
    std::fill(view.begin(), view.end(), &task);
    pthread_create(&spare, nullptr, idle, nullptr); pthread_create(&task.thread, nullptr, writer, nullptr);
    pthread_join(task.thread, nullptr); pthread_join(spare, nullptr); return shared;
}
