// Truth: 1/1
#include <algorithm>
#include <any>
#include <array>
#include <atomic>
#include <bit>
#include <cstdint>
#include <cstring>
#include <exception>
#include <functional>
#include <future>
#include <iterator>
#include <list>
#include <map>
#include <memory>
#include <numeric>
#include <optional>
#include <pthread.h>
#include <queue>
#include <ranges>
#include <set>
#include <span>
#include <stack>
#include <string>
#include <tuple>
#include <unordered_map>
#include <utility>
#include <variant>
#include <vector>
struct Task { long count = 0; pthread_t thread{}; };
static int shared;

static pthread_t spare;
static std::pair<int, Task> both;
static std::vector<std::reference_wrapper<std::pair<int, Task>>> all;
#define task (both.second)
static void* idle(void* argument) { return argument; }
static void* writer(void*)
{
    Task* one = &all[0].get().second; one->thread = spare;
    shared += 1;
    return nullptr;
}
int main()
{
    all.push_back(both);
    pthread_create(&spare, nullptr, idle, nullptr);
    pthread_create(&task.thread, nullptr, writer, nullptr);
    pthread_join(task.thread, nullptr);
    pthread_join(spare, nullptr);
    return shared;
}
