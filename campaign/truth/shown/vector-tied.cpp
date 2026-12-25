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
using K = std::vector<Task*>;
static K held;
K* seen; static int number;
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
    
    std::tie(seen, number) = std::make_tuple(&held, 1);
    held.push_back(&task);
    pthread_create(&spare, nullptr, idle, nullptr);
    pthread_create(&task.thread, nullptr, writer, nullptr);
    pthread_join(task.thread, nullptr);
    pthread_join(spare, nullptr);
    return shared;
}
