// Truth: 1
#include <array>
#include <functional>
#include <memory>
#include <optional>
#include <pthread.h>
#include <vector>
template <class T> struct Task4 { int count = 0; pthread_t thread{}; T value{}; };
static Task4<int> task;
static std::vector<std::reference_wrapper<Task4<int>>> held(1, std::ref(task));
static int shared;
static pthread_t spare;
static void* idle(void* a) { return a; }
static void* writer(void* argument) { held.front().get().thread = spare; shared += 1; return argument; }
int main() { pthread_create(&spare, nullptr, idle, nullptr); pthread_create(&task.thread, nullptr, writer, nullptr); pthread_join(task.thread, nullptr); return shared; }
