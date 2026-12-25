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
using T = std::vector<Task*>*;
static T* held;
[[maybe_unused]] static void set(T& to, T one) { to = one; }
static void* idle(void* argument) { return argument; }
static void* writer(void*)
{
    Task* one = list[0];
    one->thread = spare;
    shared += 1;
    return nullptr;
}
int main()
{
    
    { static std::pair<int, T> kept; held = &kept.second; std::construct_at(std::addressof(std::get<1>(kept)), T(&list)); }
    (*held)->push_back(&task);
    pthread_create(&spare, nullptr, idle, nullptr);
    pthread_create(&task.thread, nullptr, writer, nullptr);
    pthread_join(task.thread, nullptr);
    pthread_join(spare, nullptr);
    return shared;
}
