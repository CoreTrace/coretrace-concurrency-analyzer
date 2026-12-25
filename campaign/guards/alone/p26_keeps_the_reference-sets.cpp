// Truth: 1
#include <pthread.h>
#include <vector>
struct Task { int count = 0; pthread_t thread{}; };
static Task task;
static Task other;
struct Holder { Task*& where; explicit Holder(Task*& place) : where(place) {} };
static pthread_t spare;
static int shared;
static void* idle(void* x) { return x; }
static void* writer(void*) { Task* one = &other; std::vector<Holder> held; held.emplace_back(one); held[0].where = &task; one->thread = spare; shared += 1; return nullptr; }
int main()
{
    
    pthread_create(&spare, nullptr, idle, nullptr); pthread_create(&task.thread, nullptr, writer, nullptr);
    pthread_join(task.thread, nullptr); pthread_join(spare, nullptr); return shared;
}
