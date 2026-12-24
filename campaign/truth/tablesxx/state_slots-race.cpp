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
enum class State { Free, Busy };
struct Slot { State state = State::Free; std::string name; Task* task = nullptr; };
static std::array<Slot, 4> slots;
static void put(Task* one)
{
    slots[2].state = State::Busy; slots[2].name = "x"; slots[2].task = one;
}
static Task* take()
{
    for (const Slot& slot : slots) if (slot.state == State::Busy && slot.name == "x") return slot.task;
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
