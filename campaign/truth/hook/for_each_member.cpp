// Truth: 1
#include <algorithm>
#include <array>
#include <functional>
#include <iostream>
#include <memory>
#include <numeric>
#include <optional>
#include <pthread.h>
#include <string>
#include <utility>
#include <variant>
#include <vector>
struct Task { int count = 0; pthread_t thread{}; void (*hook)(int&) = nullptr; };
Task task;
static int shared;
void other(int&);
static void* writer(void* argument)
{
    Task* mine = static_cast<Task*>(argument);
    (void)mine;
    std::array<int, 2> values{1, 2}; std::for_each(values.begin(), values.end(), mine->hook);
    shared += 1;
    return nullptr;
}
int main()
{
    task.hook = other;
    pthread_create(&task.thread, nullptr, writer, &task);
    pthread_join(task.thread, nullptr);
    return shared;
}
