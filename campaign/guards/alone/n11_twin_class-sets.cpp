// Truth: 1
#include <pthread.h>
#include <vector>
struct Base { long before = 0; };
struct Twin : Base { int count = 0; pthread_t thread{}; };
struct Task : Base { int count = 0; pthread_t thread{}; };
static Task task;
static std::vector<Task*> all;
static pthread_t spare;
static int shared;
static void clear(Twin& twin) { twin.count = 0; twin.thread = pthread_t{}; }
static void reset(Task& one) { one.count = 0; }
static void* idle(void* x) { return x; }
static void* writer(void* x) { all[0]->thread = spare; shared += 1; return x; }
int main()
{
    Twin twin; clear(twin); reset(task);
    all.push_back(&task);
    pthread_create(&spare, nullptr, idle, nullptr); pthread_create(&task.thread, nullptr, writer, nullptr);
    pthread_join(task.thread, nullptr); pthread_join(spare, nullptr); return shared;
}
