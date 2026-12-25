// Truth: 0/0
#include <algorithm>
#include <array>
#include <atomic>
#include <functional>
#include <iterator>
#include <memory>
#include <numeric>
#include <pthread.h>
#include <ranges>
#include <span>
#include <tuple>
#include <utility>
#include <vector>
struct Task { long count[2]{}; pthread_t thread{}; };
static Task task;
static int shared;
static pthread_t spare;
static void* idle(void* argument) { return argument; }
static std::vector<long*> view;
static void* writer(void* argument)
{
    (void)argument;
    std::vector<long*> other; std::copy(view.begin(), view.end(), std::back_inserter(other)); *other[0] = 1L;
    shared += 1;
    return nullptr;
}
int main()
{
    view.push_back(&task.count[1]);
    pthread_create(&spare, nullptr, idle, nullptr);
    pthread_create(&task.thread, nullptr, writer, nullptr);
    pthread_join(task.thread, nullptr);
    pthread_join(spare, nullptr);
    return shared;
}
