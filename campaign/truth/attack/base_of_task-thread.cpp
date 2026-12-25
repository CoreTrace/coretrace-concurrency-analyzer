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
struct Base { long number = 0; int small = 0; };
struct Bigger : Base { int more = 0; pthread_t thread{}; };
static Bigger bigger;
#define task bigger
static std::vector<std::reference_wrapper<Base>> all;
static void* idle(void* argument) { return argument; }
static void* writer(void*)
{
    Base& found = all[0].get(); Bigger* one = static_cast<Bigger*>(&found); one->more = 1; one->thread = spare;
    shared += 1;
    return nullptr;
}
int main()
{
    all.push_back(bigger);
    pthread_create(&spare, nullptr, idle, nullptr);
    pthread_create(&task.thread, nullptr, writer, nullptr);
    pthread_join(task.thread, nullptr);
    pthread_join(spare, nullptr);
    return shared;
}
