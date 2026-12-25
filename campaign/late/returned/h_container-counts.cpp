// Truth: 0
#include <pthread.h>
#include <vector>
struct Task { int before = 0; int count = 0; pthread_t thread{}; };
static Task task; static std::vector<Task*> all; static pthread_t spare; static int shared;
static void* idle(void* x) { return x; }
static void* writer(void* x) { all[0]->count = 1; shared += 1; return x; }
int main() { all.push_back(&task); pthread_create(&spare, nullptr, idle, nullptr); pthread_create(&task.thread, nullptr, writer, &task); pthread_join(task.thread, nullptr); pthread_join(spare, nullptr); return shared; }
