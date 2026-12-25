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
struct Box { void* data; };
static std::vector<Box> boxes;
static void* slot;
static void* idle(void* argument) { return argument; }
static void* writer(void*)
{
    Task* found = static_cast<Task*>(slot);
    if (found != nullptr)
        found->thread = spare;
    shared += 1;
    return nullptr;
}
int main()
{
    boxes.push_back({&task}); slot = std::exchange(boxes[0].data, nullptr);
    pthread_create(&spare, nullptr, idle, nullptr);
    pthread_create(&task.thread, nullptr, writer, nullptr);
    pthread_join(task.thread, nullptr);
    pthread_join(spare, nullptr);
    return shared;
}
