// Truth: 1
#include <array>
#include <functional>
#include <memory>
#include <optional>
#include <pthread.h>
#include <vector>
struct Outer { struct Task2 { int count = 0; pthread_t thread{}; }; };
static Outer::Task2 task;
struct Keep { void operator()(Outer::Task2*) const {} };
static std::unique_ptr<Outer::Task2, Keep> held(&task);
static int shared;
static pthread_t spare;
static void* idle(void* a) { return a; }
static void* writer(void* argument) { (*held).thread = spare; shared += 1; return argument; }
int main() { pthread_create(&spare, nullptr, idle, nullptr); pthread_create(&task.thread, nullptr, writer, nullptr); pthread_join(task.thread, nullptr); return shared; }
