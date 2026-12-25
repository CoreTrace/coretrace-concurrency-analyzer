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
class Ring { std::array<Task*, 8> tasks{}; std::size_t head = 0, count = 0; public:
    void push(Task* one) { tasks[(head + count++) % tasks.size()] = one; }
    Task* pop() { if (count == 0) return nullptr; Task* one = tasks[head]; head = (head + 1) % tasks.size(); --count; return one; } };
static Ring ring;
static void put(Task* one)
{
    ring.push(one);
}
static Task* take()
{
    return ring.pop();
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
