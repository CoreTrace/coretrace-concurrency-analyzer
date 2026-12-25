// Truth: 1
#include <array>
#include <functional>
#include <memory>
#include <optional>
#include <pthread.h>
#include <vector>
union Task12 { struct { int count; pthread_t thread; }; char bytes[64]; };
static Task12 task;
struct Keep { void operator()(Task12*) const {} };
static std::unique_ptr<Task12, Keep> held(&task);
static int shared;
static pthread_t spare;
static void* idle(void* a) { return a; }
static void* writer(void* argument) { (*held).thread = spare; shared += 1; return argument; }
int main() { pthread_create(&spare, nullptr, idle, nullptr); pthread_create(&task.thread, nullptr, writer, nullptr); pthread_join(task.thread, nullptr); return shared; }
