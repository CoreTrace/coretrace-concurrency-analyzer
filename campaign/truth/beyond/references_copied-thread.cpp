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
static Task* slot; static std::vector<std::reference_wrapper<Task*>> all; static Task* slots[1];
static void* idle(void* argument) { return argument; }
static void* writer(void* argument)
{
    (void)argument;
    std::copy(all.begin(), all.end(), slots); Task* one = slots[0]; one->thread = spare;
    shared += 1;
    return nullptr;
}
int main()
{
    slot = &task; all.push_back(slot);
    pthread_create(&spare, nullptr, idle, nullptr);
    pthread_create(&task.thread, nullptr, writer, nullptr);
    pthread_join(task.thread, nullptr);
    pthread_join(spare, nullptr);
    return shared;
}
