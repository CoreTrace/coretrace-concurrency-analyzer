// Truth: 1/1
#include <algorithm>
#include <array>
#include <functional>
#include <list>
#include <map>
#include <memory>
#include <pthread.h>
#include <span>
#include <string>
#include <tuple>
#include <utility>
#include <vector>
struct Task { long count = 0; pthread_t thread{}; };
struct Holder { long number = 0; Task* held = nullptr; Holder* next = nullptr; };
static int shared;
static Task task;
static pthread_t spare;
void elsewhere(); void give(void*);
static std::vector<Task*> list; static std::vector<std::vector<Task*>*> all;
static void* idle(void* argument) { return argument; }
static void* writer(void* argument)
{
    (void)argument;
    Task* one = all[0]->front(); one->thread = spare;
    shared += 1;
    return nullptr;
}
int main()
{
    list.push_back(&task); all.push_back(&list);
    pthread_create(&spare, nullptr, idle, nullptr);
    pthread_create(&task.thread, nullptr, writer, nullptr);
    pthread_join(task.thread, nullptr);
    pthread_join(spare, nullptr);
    return shared;
}
