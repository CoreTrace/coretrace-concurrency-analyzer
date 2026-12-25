// Truth: 0/0
#include <algorithm>
#include <functional>
#include <iostream>
#include <memory>
#include <pthread.h>
#include <string>
#include <vector>
struct Task { int count = 0; pthread_t thread{}; std::string text = "a"; };
static Task task;
static int shared;
static void* writer(void* argument);
struct Runner { virtual ~Runner() = default; virtual void start() { pthread_create(&task.thread, nullptr, writer, &task); } virtual void stop() { pthread_join(task.thread, nullptr); } };
struct Shape { virtual ~Shape() = default; virtual int area() const { return 1; } };
struct Square : Shape { int side = 2; int area() const override { return side * side; } };
static void* writer(void* argument)
{
    Task* mine = static_cast<Task*>(argument);
    std::vector<int> v{2, 1}; std::sort(v.begin(), v.end(), [](int a, int b) { return a < b; }); mine->count = v[0];
    shared += 1;
    return nullptr;
}
int main()
{
    Runner runner;
    runner.start();
    runner.stop();
    return shared;
}
