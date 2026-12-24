// Truth: 0/0
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <fstream>
#include <functional>
#include <iomanip>
#include <iostream>
#include <map>
#include <memory>
#include <mutex>
#include <numeric>
#include <optional>
#include <pthread.h>
#include <queue>
#include <sstream>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>
struct Task
{
    Task* self = nullptr;
    int count = 0;
    std::string text;
    const char* name = "a";
    std::vector<int> values;
    std::map<std::string, int> seen;
    std::unordered_map<int, int> table;
    std::unique_ptr<int> owned;
    std::shared_ptr<int> common;
    std::optional<int> maybe;
    std::atomic<int> flag{0};
    std::mutex lock;
    std::function<int(int)> step;
    std::queue<int> jobs;
    pthread_t thread{};
};
void report();
static Task task;
static Task* current;
static int shared;
static void* work(void* argument)
{
    Task* mine = argument != nullptr ? static_cast<Task*>(argument) : &task;
    (void)mine;
    report(); try { if (task.count > 3) throw std::runtime_error("a"); task.count = 1; } catch (const std::exception& e) { std::printf("%s\n", e.what()); }
    shared += 1;
    return nullptr;
}
int main()
{
    task.self = &task;
    pthread_create(&task.thread, nullptr, work, nullptr);
    pthread_join(task.thread, nullptr);
    return shared;
}
