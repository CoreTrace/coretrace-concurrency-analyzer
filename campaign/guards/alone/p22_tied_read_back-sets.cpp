// Truth: 1
#include <pthread.h>
#include <tuple>
struct Task { int count = 0; pthread_t thread{}; };
static Task task;
Task*& seen();
static pthread_t spare;
static int shared;
static void* idle(void* x) { return x; }
static void* writer(void*) { seen()->thread = spare; shared += 1; return nullptr; }
int main()
{
    int number = 0; std::tie(seen(), number) = std::make_tuple(&task, 1);
    pthread_create(&spare, nullptr, idle, nullptr); pthread_create(&task.thread, nullptr, writer, nullptr);
    pthread_join(task.thread, nullptr); pthread_join(spare, nullptr); return shared;
}
