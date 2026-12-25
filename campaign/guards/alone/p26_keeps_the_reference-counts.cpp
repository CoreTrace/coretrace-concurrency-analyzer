// Truth: 0
#include <pthread.h>
#include <vector>
struct Task { int count = 0; pthread_t thread{}; };
static Task task;
static Task other;
static pthread_t spare;
static int shared;
static void* idle(void* x) { return x; }
static void* writer(void*) { Task* one = &other; std::vector<Task*> held; held.emplace_back(one); held[0] = &task; one->thread = spare; shared += 1; return nullptr; }
int main()
{
    
    pthread_create(&spare, nullptr, idle, nullptr); pthread_create(&task.thread, nullptr, writer, nullptr);
    pthread_join(task.thread, nullptr); pthread_join(spare, nullptr); return shared;
}
