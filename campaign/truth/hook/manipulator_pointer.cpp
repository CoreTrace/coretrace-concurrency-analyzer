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
struct Task { int count = 0; pthread_t thread{}; };
Task task;
static int shared;
extern std::ostream& (*mark)(std::ostream&);
static void* writer(void* argument)
{
    Task* mine = static_cast<Task*>(argument);
    (void)mine;
    std::cout << mark;
    shared += 1;
    return nullptr;
}
int main()
{
    
    pthread_create(&task.thread, nullptr, writer, &task);
    pthread_join(task.thread, nullptr);
    return shared;
}
