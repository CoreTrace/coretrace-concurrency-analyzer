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
static std::shared_ptr<long> view;
static void* writer(void* argument)
{
    (void)argument;
    long made = 1L; std::swap(*view, made);
    shared += 1;
    return nullptr;
}
int main()
{
    view = std::shared_ptr<long>(std::make_shared<int>(1), &task.count[1]);
    pthread_create(&spare, nullptr, idle, nullptr);
    pthread_create(&task.thread, nullptr, writer, nullptr);
    pthread_join(task.thread, nullptr);
    pthread_join(spare, nullptr);
    return shared;
}
