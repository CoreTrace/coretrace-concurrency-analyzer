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
static Holder first; static std::vector<Holder*> all; static Task* slots[1];
static void* idle(void* argument) { return argument; }
static void* writer(void* argument)
{
    (void)argument;
    std::transform(all.begin(), all.end(), slots, [](Holder* in) { return in->held; }); Task* one = slots[0]; one->thread = spare;
    shared += 1;
    return nullptr;
}
int main()
{
    first.held = &task; all.push_back(&first);
    pthread_create(&spare, nullptr, idle, nullptr);
    pthread_create(&task.thread, nullptr, writer, nullptr);
    pthread_join(task.thread, nullptr);
    pthread_join(spare, nullptr);
    return shared;
}
