// Truth: 1
#include <pthread.h>
#include <tuple>
struct Task { int count = 0; pthread_t thread{}; };
static Task task;
static pthread_t spare;
static int shared;
Task*& seen();
void other();
static void* idle(void* x) { return x; }
static void* writer(void* x) { other(); shared += 1; return x; }
int main()
{
    int number = 0;
    std::tie(seen(), number) = std::make_tuple(&task, 1);
    pthread_create(&spare, nullptr, idle, nullptr); pthread_create(&task.thread, nullptr, writer, nullptr);
    pthread_join(task.thread, nullptr); pthread_join(spare, nullptr); return shared + number;
}
