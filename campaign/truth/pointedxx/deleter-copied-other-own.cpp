// Truth: 0
#include <algorithm>
#include <atomic>
#include <functional>
#include <future>
#include <memory>
#include <mutex>
#include <numeric>
#include <pthread.h>
#include <tuple>
#include <utility>
#include <vector>
struct Task { int count = 0; pthread_t thread{}; };
static Task task;
static int shared;
static std::once_flag flag;
static int ready;
static pthread_t spare;
void other(int);
static void* idle(void* a) { return a; }
static void init(int) { ready = 1; }
static void moves(int) { pthread_create(&spare, nullptr, idle, nullptr); task.thread = spare; }

static void* writer(void* argument) { std::vector<int> v(2, 1); void (*h)(int) = other; void (*f)(int) = init; __builtin_memcpy(&f, &h, sizeof f); std::unique_ptr<int, void (*)(int*)> g(nullptr, nullptr); (f)(1); shared += 1; return argument; }
int main(int argc, char**) { ready = argc; pthread_create(&task.thread, nullptr, writer, nullptr); pthread_join(task.thread, nullptr); return shared; }
