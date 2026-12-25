// Truth: 0
#include <functional>
#include <future>
#include <mutex>
#include <pthread.h>
struct Task { int count = 0; pthread_t thread{}; };
static Task task;
static int shared;
static pthread_t spare;
static void* idle(void* a) { return a; }
int other(); std::future<int> elsewhere(); std::packaged_task<int()> made();
static int one() { return 1; }
static int sets() { task.thread = spare; return 1; }
static std::promise<int> promise;
static void* writer(void* argument) { std::promise<int> p; auto f = p.get_future(); p.set_exception(std::make_exception_ptr(other())); try { f.get(); } catch (int n) { task.count = n; }; shared += 1; return argument; }
int main() { pthread_create(&spare, nullptr, idle, nullptr); pthread_create(&task.thread, nullptr, writer, nullptr); pthread_join(task.thread, nullptr); return shared; }
