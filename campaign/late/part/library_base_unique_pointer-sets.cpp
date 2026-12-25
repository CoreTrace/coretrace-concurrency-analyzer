// Truth: 1
#include <cstddef>
#include <functional>
#include <list>
#include <map>
#include <memory>
#include <optional>
#include <pthread.h>
#include <utility>
#include <vector>
struct Other { long number = 0; };
using Lib = std::pair<pthread_t, long>;
struct Task : Other, Lib { char more = 0; int count = 0; };
static Task task;
static std::vector<Task*> all;
static void clear(Task& one) { one.count = 0; one.more = 0; }
struct Keep { void operator()(Lib*) const {} void operator()(Task*) const {} };
static std::unique_ptr<Lib, Keep> base;
static pthread_t spare;
static int shared;
static void* idle(void* x) { return x; }
static void* writer(void*) { (*base).first = spare; shared += 1; return nullptr; }
int main()
{
    clear(task); all.push_back(&task); base = std::unique_ptr<Lib, Keep>(&task);
    pthread_create(&spare, nullptr, idle, nullptr); pthread_create(&task.first, nullptr, writer, nullptr);
    pthread_join(task.first, nullptr); pthread_join(spare, nullptr); return shared;
}
