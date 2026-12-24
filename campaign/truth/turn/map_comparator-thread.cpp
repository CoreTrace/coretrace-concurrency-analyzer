// Truth: 1/1
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstring>
#include <deque>
#include <mutex>
#include <type_traits>
#include <functional>
#include <future>
#include <iterator>
#include <map>
#include <memory>
#include <numeric>
#include <optional>
#include <pthread.h>
#include <ranges>
#include <span>
#include <sstream>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <variant>
#include <vector>
static pthread_t spare;
struct First { long one = 0; };
struct Second { long two = 0; };
struct Nothing { void operator()(void*) const {} };
struct Task { long count = 0; pthread_t thread{}; };
static int shared;
static Task task;
struct ByField { bool operator()(Task* one, Task* two) const { if (one != nullptr) one->thread = spare; return one < two; } };
static std::map<Task*, int, ByField> all;
static void* idle(void* argument) { return argument; }
static void* writer(void*)
{
    static_cast<void>(all.find(&task));
    shared += 1;
    return nullptr;
}
int main()
{
    all[&task] = 1;
    pthread_create(&spare, nullptr, idle, nullptr);
    pthread_create(&task.thread, nullptr, writer, nullptr);
    pthread_join(task.thread, nullptr);
    pthread_join(spare, nullptr);
    return shared;
}
