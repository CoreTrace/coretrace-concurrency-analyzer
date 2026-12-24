// Truth: 1/1
#include <algorithm>
#include <array>
#include <iterator>
#include <numeric>
#include <pthread.h>
#include <ranges>
#include <span>
#include <tuple>
#include <utility>
#include <vector>
struct Task { long count = 0; pthread_t thread{}; };
static int shared;
static Task task;
static pthread_t spare;
static Task* slots[2];
static void* idle(void* argument) { return argument; }
static void* writer(void*)
{
    Task* found = slots[0];
    if (found != nullptr)
        found->thread = spare;
    shared += 1;
    return nullptr;
}
int main()
{
    int from[1] = {0}; std::span<Task*> view(slots); std::ranges::transform(from, view.begin(), [](int) { return &task; });
    pthread_create(&spare, nullptr, idle, nullptr);
    pthread_create(&task.thread, nullptr, writer, nullptr);
    pthread_join(task.thread, nullptr);
    pthread_join(spare, nullptr);
    return shared;
}
