// Truth: 1/1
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
static Task first;
static std::vector<Task*> tasks;
static int shared;
static pthread_t spare;
static void* idle(void* argument) { return argument; }
static void* work(void* argument)
{
    Task* mine = static_cast<Task*>(argument);
    (void)mine;
    std::vector<Task*> other; std::copy(tasks.begin(), tasks.end(), std::back_inserter(other)); other[0]->thread = spare;
    shared += 1;
    return nullptr;
}
int main()
{
    Task* task = &first; tasks.push_back(task);
    pthread_create(&spare, nullptr, idle, nullptr);
    pthread_create(&task->thread, nullptr, work, task);
    pthread_join(task->thread, nullptr);
    pthread_join(spare, nullptr);
    return shared;
}
