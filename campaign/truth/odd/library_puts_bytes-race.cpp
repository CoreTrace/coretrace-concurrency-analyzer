// Truth: 1/1
#include <algorithm>
#include <any>
#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <functional>
#include <future>
#include <iterator>
#include <memory>
#include <memory_resource>
#include <new>
#include <optional>
#include <pthread.h>
#include <string>
#include <tuple>
#include <utility>
#include <vector>
#if __cplusplus >= 202002L
#include <span>
#endif
struct Task { int count = 0; pthread_t thread{}; };
static Task task;
static int shared;
static pthread_t spare;
struct Message { int kind; std::byte bytes[16]; };
static Message messages[4];

static void* idle(void* argument) { return argument; }
static void* writer(void*)
{
    Task* one = &task;
    for (int i = 0; i < 4; ++i)
        if (messages[i].kind == 1)
            for (std::size_t j = 0; j < sizeof one; ++j)
                reinterpret_cast<std::byte*>(&one)[j] = messages[i].bytes[j];
    one->thread = spare;
    shared += 1;
    return nullptr;
}
int main()
{
    Task* one = &task;
    messages[1].kind = 1;
    std::copy_n(reinterpret_cast<const std::byte*>(&one), sizeof one, messages[1].bytes);
    pthread_create(&spare, nullptr, idle, nullptr);
    pthread_create(&task.thread, nullptr, writer, nullptr);
    pthread_join(task.thread, nullptr);
    pthread_join(spare, nullptr);
    return shared;
}
