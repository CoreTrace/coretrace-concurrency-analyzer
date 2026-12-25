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
class Queue { std::deque<Task*> tasks; std::mutex lock; std::condition_variable ready; public:
    void push(Task* one) { { const std::lock_guard guard(lock); tasks.push_back(one); } ready.notify_one(); }
    Task* pop() { std::unique_lock guard(lock); ready.wait(guard, [this] { return !tasks.empty(); }); Task* one = tasks.front(); tasks.pop_front(); return one; } };
static Queue queue;
static void put(Task* one)
{
    queue.push(one);
}
static Task* take()
{
    return queue.pop();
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
