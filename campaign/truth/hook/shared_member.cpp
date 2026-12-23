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
struct Task { int count = 0; pthread_t thread{}; std::shared_ptr<int> kept; };
Task task;
static int shared;

static void* writer(void* argument)
{
    Task* mine = static_cast<Task*>(argument);
    (void)mine;
    mine->kept.reset();
    shared += 1;
    return nullptr;
}
int main()
{
    task.kept = std::make_shared<int>(1);
    pthread_create(&task.thread, nullptr, writer, &task);
    pthread_join(task.thread, nullptr);
    return shared;
}
