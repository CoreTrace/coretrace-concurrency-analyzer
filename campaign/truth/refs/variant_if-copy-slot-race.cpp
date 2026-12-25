// Truth: 1/1
#include <algorithm>
#include <any>
#include <array>
#include <deque>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <pthread.h>
#include <tuple>
#include <utility>
#include <variant>
#include <vector>
struct Task { int count = 0; pthread_t thread{}; };
static Task task;
static int shared;
static pthread_t spare;
static std::vector<Task*> list;
static Task* slot_of_task;
static std::optional<Task*> box;
using T = Task**;
static std::variant<int, T> held;
[[maybe_unused]] static void set(T& to, T one) { to = one; }
static void* idle(void* argument) { return argument; }
static void* writer(void*)
{
    Task* one = slot_of_task;
    one->thread = spare;
    shared += 1;
    return nullptr;
}
int main()
{
    held.emplace<1>();
    { const T one = &slot_of_task; std::copy_n(&one, 1, &*std::get_if<1>(&held)); }
    *(*std::get_if<1>(&held)) = &task;
    pthread_create(&spare, nullptr, idle, nullptr);
    pthread_create(&task.thread, nullptr, writer, nullptr);
    pthread_join(task.thread, nullptr);
    pthread_join(spare, nullptr);
    return shared;
}
