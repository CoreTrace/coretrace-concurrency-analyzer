// Truth: 1
#include <pthread.h>
#include <vector>
struct Task { int count = 0; pthread_t thread{}; };
struct Holder { Task*& where; explicit Holder(Task*& place) : where(place) {} };
static Task task, other;
static int shared;
static void* idle(void* x) { return x; }
static void* writer(void*) { shared += 1; return nullptr; }
int main()
{
    Task* one = &task;
    std::vector<Holder> kept;
    kept.emplace_back(one);
    pthread_create(&other.thread, nullptr, idle, nullptr); pthread_create(&task.thread, nullptr, writer, nullptr);
    kept[0].where = &other;
    pthread_join(one->thread, nullptr);
    return shared;
}
