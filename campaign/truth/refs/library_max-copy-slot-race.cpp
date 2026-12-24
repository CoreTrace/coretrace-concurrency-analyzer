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
#include <iterator>
#include <new>
#include <span>
struct Task { int count = 0; pthread_t thread{}; };
static Task task;
static int shared;
static pthread_t spare;
static std::vector<Task*> list;
static Task* slot_of_task;
static std::optional<Task*> box;
using T = Task**;
static T held, other_one;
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
    
    { const_cast<T&>(std::max(held, other_one)) = &slot_of_task; const T one_more[1] = {&slot_of_task}; std::copy(one_more, one_more + 1, std::addressof(const_cast<T&>(std::min(held, other_one)))); }
    *(held) = &task;
    pthread_create(&spare, nullptr, idle, nullptr);
    pthread_create(&task.thread, nullptr, writer, nullptr);
    pthread_join(task.thread, nullptr);
    pthread_join(spare, nullptr);
    return shared;
}
