// Truth: 1/1
#include <algorithm>
#include <array>
#include <atomic>
#include <condition_variable>
#include <cstddef>
#include <deque>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <pthread.h>
#include <queue>
#include <string>
#include <unordered_map>
#include <utility>
#include <variant>
#include <vector>
struct Task { int count = 0; pthread_t thread{}; };
static Task task;
static int shared;
static pthread_t spare;
class Registry { std::unordered_map<int, Task*> tasks; int next = 1; public:
    static Registry& instance() { static Registry kept; return kept; }
    int add(Task* one) { tasks.emplace(next, one); return next++; }
    Task* find(int number) const { const auto at = tasks.find(number); return at == tasks.end() ? nullptr : at->second; } };
static void put(Task* one)
{
    Registry::instance().add(one);
}
static Task* take()
{
    return Registry::instance().find(1);
}
static void* idle(void* argument) { return argument; }
static void* writer(void* argument)
{
    Task* one = take();
    if (one != nullptr)
        one->thread = spare;
    shared += 1;
    return argument;
}
int main()
{
    put(&task);
    pthread_create(&spare, nullptr, idle, nullptr);
    pthread_create(&task.thread, nullptr, writer, nullptr);
    pthread_join(task.thread, nullptr);
    pthread_join(spare, nullptr);
    return shared;
}
