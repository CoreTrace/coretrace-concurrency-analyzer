// Truth: 1/1
#include <algorithm>
#include <any>
#include <array>
#include <atomic>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <pthread.h>
#include <span>
#include <tuple>
#include <utility>
#include <variant>
#include <vector>
struct Task { int count = 0; pthread_t thread{}; };
struct Holder { int number = 0; Task* task = nullptr; };
static int shared;
static Task task;
static pthread_t spare;
using K = std::pair<int, Task*>;
static K held;
std::function<Task*(K&)> seen; std::function<void()> run;
void elsewhere();
static void* idle(void* argument) { return argument; }
static void* writer(void*)
{
    elsewhere();
    shared += 1;
    return nullptr;
}
int main()
{
    
    K& mine = held; run = [&mine] { seen(mine); };
    held.second = &task;
    pthread_create(&spare, nullptr, idle, nullptr);
    pthread_create(&task.thread, nullptr, writer, nullptr);
    pthread_join(task.thread, nullptr);
    pthread_join(spare, nullptr);
    return shared;
}
