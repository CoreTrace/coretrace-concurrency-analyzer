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
struct Slot { bool used = false; Task* task = nullptr; };
static std::vector<Slot> slots(4);
static void put(Task* one)
{
    for (std::size_t i = 0; i < slots.size(); ++i) if (!slots[i].used) { slots[i].used = true; slots[i].task = one; return; }
}
static Task* take()
{
    for (std::size_t i = 0; i < slots.size(); ++i) if (slots[i].used) return slots[i].task;
    return nullptr;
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
