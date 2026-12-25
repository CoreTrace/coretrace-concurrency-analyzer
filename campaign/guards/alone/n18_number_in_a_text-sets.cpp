// Truth: 1
#include <cstdint>
#include <iostream>
#include <pthread.h>
#include <sstream>
#include <string>
struct Task { int count = 0; pthread_t thread{}; };
static Task task;
static std::stringstream text;
static pthread_t spare;
static int shared;
static void* idle(void* x) { return x; }
static void* writer(void*) { std::uintptr_t number = 0; text >> number; reinterpret_cast<Task*>(number)->thread = spare; shared += 1; return nullptr; }
int main()
{
    text << reinterpret_cast<std::uintptr_t>(&task);
    pthread_create(&spare, nullptr, idle, nullptr); pthread_create(&task.thread, nullptr, writer, nullptr);
    pthread_join(task.thread, nullptr); pthread_join(spare, nullptr); return shared;
}
