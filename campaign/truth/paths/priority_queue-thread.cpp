// Truth: 1/1
#include <algorithm>
#include <array>
#include <deque>
#include <functional>
#include <list>
#include <map>
#include <memory>
#include <optional>
#include <pthread.h>
#include <queue>
#include <set>
#include <string>
#include <tuple>
#include <unordered_map>
#include <utility>
#include <vector>
struct Task { long count = 0; pthread_t thread{}; };
static int shared;
static Task task;
static pthread_t spare;
struct Later { bool operator()(Task* a, Task* b) const { return a->count > b->count; } };
static std::priority_queue<Task*, std::vector<Task*>, Later> all;
static void* idle(void* argument) { return argument; }
static void* writer(void*)
{
    Task* one = all.top(); one->thread = spare;
    shared += 1;
    return nullptr;
}
int main()
{
    all.push(&task);
    pthread_create(&spare, nullptr, idle, nullptr);
    pthread_create(&task.thread, nullptr, writer, nullptr);
    pthread_join(task.thread, nullptr);
    pthread_join(spare, nullptr);
    return shared;
}
