// Truth: 0/0
#include <algorithm>
#include <functional>
#include <iostream>
#include <list>
#include <map>
#include <memory>
#include <pthread.h>
#include <set>
#include <string>
#include <unordered_map>
#include <vector>
struct Task { int count = 0; pthread_t thread{}; std::string text = "a"; };
static Task task;
static std::vector<std::reference_wrapper<Task>> tasks;
static int shared;
static pthread_t spare;
static void* idle(void* argument) { return argument; }
static void* writer(void* argument)
{
    Task* mine = static_cast<Task*>(argument);
    (void)mine;
    std::vector<int> values{2, 1}; std::sort(values.begin(), values.end()); mine->count = values[0];
    shared += 1;
    return nullptr;
}
int main()
{
    tasks.push_back(task);
    pthread_create(&spare, nullptr, idle, nullptr);
    pthread_create(&task.thread, nullptr, writer, &task);
    pthread_join(task.thread, nullptr);
    pthread_join(spare, nullptr);
    return shared;
}
