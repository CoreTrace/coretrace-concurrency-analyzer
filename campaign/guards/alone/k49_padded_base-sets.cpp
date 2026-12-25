// Truth: 1
#include <memory>
#include <pthread.h>
#include <utility>
struct Other { long number = 0; };
using Pair = std::pair<pthread_t, char>;
struct Task : Other, Pair { char more = 0; int count = 0; };
static Task task;
struct Nothing { void operator()(Pair*) const {} };
static std::unique_ptr<Pair, Nothing> base;
static void clear(Task& one) { one.count = 0; one.more = 0; }
static pthread_t spare;
static int shared;
static void* idle(void* x) { return x; }
static void* writer(void*) { base->first = spare; shared += 1; return nullptr; }
int main()
{
    clear(task); base.reset(&task);
    pthread_create(&spare, nullptr, idle, nullptr); pthread_create(&task.first, nullptr, writer, nullptr);
    pthread_join(task.first, nullptr); pthread_join(spare, nullptr); return shared;
}
