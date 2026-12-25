// Truth: 1
#include <array>
#include <functional>
#include <memory>
#include <optional>
#include <pthread.h>
#include <vector>
struct Base1 { int count = 0; pthread_t thread{}; };
struct Task8 : Base1 { int more = 0; };
static Task8 task;
static std::vector<std::reference_wrapper<Task8>> held(1, std::ref(task));
static int shared;
static pthread_t spare;
static void* idle(void* a) { return a; }
static void* writer(void* argument) { held.front().get().thread = spare; shared += 1; return argument; }
int main() { pthread_create(&spare, nullptr, idle, nullptr); pthread_create(&task.thread, nullptr, writer, nullptr); pthread_join(task.thread, nullptr); return shared; }
