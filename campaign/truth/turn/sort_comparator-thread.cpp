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
static std::vector<Task*> all;
static void* idle(void* argument) { return argument; }
static void* writer(void*)
{
    std::sort(all.begin(), all.end(), [](Task* one, Task* two) { if (one != nullptr) one->thread = spare; return one < two; });
    shared += 1;
    return nullptr;
}
int main()
{
    all.push_back(&task); all.push_back(nullptr);
    pthread_create(&spare, nullptr, idle, nullptr);
    pthread_create(&task.thread, nullptr, writer, nullptr);
    pthread_join(task.thread, nullptr);
    pthread_join(spare, nullptr);
    return shared;
}
