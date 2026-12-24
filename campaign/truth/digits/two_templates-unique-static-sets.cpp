// Truth: 1
#include <array>
#include <functional>
#include <memory>
#include <optional>
#include <pthread.h>
#include <vector>
template <class T> struct Task { int count = 0; pthread_t thread{}; T value{}; };
static Task<int> before;
static Task<long> task;
struct Keep { void operator()(Task<long>*) const {} };
static std::unique_ptr<Task<long>, Keep> held(&task);
static int shared;
static pthread_t spare;
static void* idle(void* a) { return a; }
static void* writer(void* argument) { (*held).thread = spare; shared += 1; return argument; }
int main() { pthread_create(&spare, nullptr, idle, nullptr); pthread_create(&task.thread, nullptr, writer, nullptr); pthread_join(task.thread, nullptr); return shared; }
