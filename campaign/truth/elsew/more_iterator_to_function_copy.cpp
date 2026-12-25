// Truth: 1/1
#include <algorithm>
#include <functional>
#include <memory>
#include <pthread.h>
#include <span>
#include <utility>
#include <vector>
struct Task { long count = 0; pthread_t thread{}; };
struct Holder { Task* held = nullptr; int number = 0; };
static int shared;
static Task task;
static pthread_t spare;
static std::vector<Task*> all;
std::vector<Task*> seen(1); static void put(std::vector<Task*>::iterator at) { std::copy(all.begin(), all.end(), at); }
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
    all.push_back(&task); put(seen.begin());
    pthread_create(&spare, nullptr, idle, nullptr);
    pthread_create(&task.thread, nullptr, writer, nullptr);
    pthread_join(task.thread, nullptr);
    pthread_join(spare, nullptr);
    return shared;
}
