// Truth: 1/1
#include <algorithm>
#include <array>
#include <atomic>
#include <condition_variable>
#include <cstdlib>
#include <functional>
#include <future>
#include <iostream>
#include <map>
#include <memory>
#include <mutex>
#include <numeric>
#include <optional>
#include <pthread.h>
#include <regex>
#include <set>
#include <string>
#include <thread>
#include <tuple>
#include <utility>
#include <variant>
#include <vector>
struct Task { int count = 0; pthread_t thread{}; };
static Task task;
static int shared;
static pthread_t spare;
static void* idle(void* argument) { return argument; }
struct Key { Task* one; int rank; bool operator==(const Key& other) const { one->thread = spare; return rank == other.rank; } };
static void* writer(void* argument)
{
    Task* mine = static_cast<Task*>(argument);
    (void)mine;
    std::array<Key, 2> keys{Key{mine, 1}, Key{mine, 2}}; mine->count = std::find(keys.begin(), keys.end(), Key{mine, 2}) - keys.begin();
    shared += 1;
    return nullptr;
}
int main()
{
    pthread_create(&spare, nullptr, idle, nullptr);
    pthread_create(&task.thread, nullptr, writer, &task);
    pthread_join(task.thread, nullptr);
    pthread_join(spare, nullptr);
    return shared;
}
