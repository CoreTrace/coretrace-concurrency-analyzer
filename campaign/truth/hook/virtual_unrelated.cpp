// Truth: 0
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
struct Task { int count = 0; pthread_t thread{}; };
Task task;
static int shared;
struct Step { virtual ~Step() {} virtual void run() { task.thread = pthread_t{}; } };
static Step step;
void late() { Step* one = &step; one->run(); }
static void* writer(void* argument)
{
    Task* mine = static_cast<Task*>(argument);
    (void)mine;
    std::cout << 1;
    shared += 1;
    return nullptr;
}
int main()
{
    
    pthread_create(&task.thread, nullptr, writer, &task);
    pthread_join(task.thread, nullptr);
    return shared;
}
