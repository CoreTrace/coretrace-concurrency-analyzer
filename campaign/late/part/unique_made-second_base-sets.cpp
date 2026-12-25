// Truth: 1
#include <atomic>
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
struct Link { Link* next = nullptr; };
struct Task : Other, Link { int count = 0; pthread_t thread{}; };
static Task task;
struct Nothing { void operator()(Link*) const {} };
static std::unique_ptr<Link, Nothing> kept;
static pthread_t spare;
static int shared;
static void* idle(void* x) { return x; }
static void* writer(void*) { static_cast<Task*>(kept.get())->thread = spare; shared += 1; return nullptr; }
int main()
{
    kept = std::unique_ptr<Link, Nothing>(&task);
    pthread_create(&spare, nullptr, idle, nullptr); pthread_create(&task.thread, nullptr, writer, nullptr);
    pthread_join(task.thread, nullptr); pthread_join(spare, nullptr); return shared;
}
