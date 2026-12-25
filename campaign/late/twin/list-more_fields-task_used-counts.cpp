// Truth: 0
#include <memory>
#include <pthread.h>
#include <utility>
#include <vector>
struct Other { long number = 0; };
struct Base { int count = 0; pthread_t thread{}; };
struct Task : Other, Base { int more = 0; };
struct Twin { long number = 0; int count = 0; int half = 0; pthread_t thread{}; int more = 0; int last = 0; };
static Task task;
static std::vector<Task*> all;
static std::vector<Base*> bases;
static pthread_t spare;
static int shared;
static void clear(Twin& twin) { twin.more = 0; }
static void reset(Task& one) { one.more = 0; }
static void* idle(void* x) { return x; }
static void* writer(void*) { bases[0]->count = 1; shared += 1; return nullptr; }
int main()
{
    Twin twin; clear(twin); reset(task);
    all.push_back(&task); bases.assign(all.begin(), all.end());
    pthread_create(&spare, nullptr, idle, nullptr); pthread_create(&task.thread, nullptr, writer, nullptr);
    pthread_join(task.thread, nullptr); pthread_join(spare, nullptr); return shared;
}
