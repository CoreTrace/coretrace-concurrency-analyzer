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
static Task* slot; static Task* other; static Task** where; static Task** there;
static void* idle(void* argument) { return argument; }
static void* writer(void* argument)
{
    (void)argument;
    *there = *where; Task* one = other; one->thread = spare;
    shared += 1;
    return nullptr;
}
int main()
{
    slot = &task; where = &slot; there = &other;
    pthread_create(&spare, nullptr, idle, nullptr);
    pthread_create(&task.thread, nullptr, writer, nullptr);
    pthread_join(task.thread, nullptr);
    pthread_join(spare, nullptr);
    return shared;
}
