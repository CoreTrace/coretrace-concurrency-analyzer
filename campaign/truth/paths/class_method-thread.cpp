// Truth: 1/1
#include <algorithm>
#include <array>
#include <deque>
#include <functional>
#include <list>
#include <map>
#include <memory>
#include <optional>
#include <pthread.h>
#include <queue>
#include <set>
#include <string>
#include <tuple>
#include <unordered_map>
#include <utility>
#include <vector>
struct Task { long count = 0; pthread_t thread{}; };
static int shared;
static Task task;
static pthread_t spare;
class Tasks { std::vector<Task*> all; public: void add(Task* one) { all.push_back(one); } std::vector<Task*>::iterator begin() { return all.begin(); } std::vector<Task*>::iterator end() { return all.end(); } };
static Tasks tasks;
static void* idle(void* argument) { return argument; }
static void* writer(void*)
{
    for (Task* one : tasks) { one->thread = spare; }
    shared += 1;
    return nullptr;
}
int main()
{
    tasks.add(&task);
    pthread_create(&spare, nullptr, idle, nullptr);
    pthread_create(&task.thread, nullptr, writer, nullptr);
    pthread_join(task.thread, nullptr);
    pthread_join(spare, nullptr);
    return shared;
}
