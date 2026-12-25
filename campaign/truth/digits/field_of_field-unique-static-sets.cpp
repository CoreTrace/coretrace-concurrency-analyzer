// Truth: 1
#include <array>
#include <functional>
#include <memory>
#include <optional>
#include <pthread.h>
#include <vector>
struct Inner { int count = 0; pthread_t thread{}; };
struct Middle { Inner in; };
struct Task : Middle {};
static Task task;
struct Keep { void operator()(Task*) const {} };
static std::unique_ptr<Task, Keep> held(&task);
static int shared;
static pthread_t spare;
static void* idle(void* a) { return a; }
static void* writer(void* argument) { (*held).in.thread = spare; shared += 1; return argument; }
int main() { pthread_create(&spare, nullptr, idle, nullptr); pthread_create(&task.in.thread, nullptr, writer, nullptr); pthread_join(task.in.thread, nullptr); return shared; }
