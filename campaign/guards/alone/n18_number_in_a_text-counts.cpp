// Truth: 0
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
static void* writer(void*) { int number = 0; text >> number; task.count = number; shared += 1; return nullptr; }
int main()
{
    text << 1;
    pthread_create(&spare, nullptr, idle, nullptr); pthread_create(&task.thread, nullptr, writer, nullptr);
    pthread_join(task.thread, nullptr); pthread_join(spare, nullptr); return shared;
}
