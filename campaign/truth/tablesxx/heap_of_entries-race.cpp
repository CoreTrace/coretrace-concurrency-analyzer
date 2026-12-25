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
struct Entry { int priority; Task* task; bool operator<(const Entry& other) const { return priority < other.priority; } };
static std::priority_queue<Entry> entries;
static void put(Task* one)
{
    entries.push({3, one});
}
static Task* take()
{
    if (entries.empty()) return nullptr;
    Task* one = entries.top().task; entries.pop(); return one;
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
