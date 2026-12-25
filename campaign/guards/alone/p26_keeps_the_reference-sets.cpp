// Truth: 1
#include <pthread.h>
#include <vector>
struct Task { int count = 0; pthread_t thread{}; };
struct Holder { Task*& where; explicit Holder(Task*& place) : where(place) {} };
static Task task;
static Task* one = &task;
static std::vector<Holder> all;
static pthread_t spare;
static int shared;
static void* idle(void* x) { return x; }
static void* writer(void* x) { all[0].where->thread = spare; shared += 1; return x; }
int main()
{
    all.emplace_back(one);
    pthread_create(&spare, nullptr, idle, nullptr); pthread_create(&task.thread, nullptr, writer, nullptr);
    pthread_join(task.thread, nullptr); pthread_join(spare, nullptr); return shared;
}
