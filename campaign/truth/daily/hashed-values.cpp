// Truth: 0/0
#include <algorithm>
#include <deque>
#include <iostream>
#include <map>
#include <memory>
#include <numeric>
#include <pthread.h>
#include <queue>
#include <string>
#include <unordered_map>
#include <vector>
struct Task { int count = 0; pthread_t thread{}; std::string text = "a"; std::vector<int> values; };
static std::unordered_map<int, std::unique_ptr<Task>> tasks;
static int shared;
static pthread_t spare;
static void* idle(void* argument) { return argument; }
static void* work(void* argument)
{
    Task* mine = static_cast<Task*>(argument);
    (void)mine;
    mine->values.push_back(1); mine->count = std::accumulate(mine->values.begin(), mine->values.end(), 0);
    shared += 1;
    return nullptr;
}
int main()
{
    auto made = std::make_unique<Task>(); Task* task = made.get(); tasks.emplace(1, std::move(made));
    pthread_create(&spare, nullptr, idle, nullptr);
    pthread_create(&task->thread, nullptr, work, task);
    pthread_join(task->thread, nullptr);
    pthread_join(spare, nullptr);
    return shared;
}
