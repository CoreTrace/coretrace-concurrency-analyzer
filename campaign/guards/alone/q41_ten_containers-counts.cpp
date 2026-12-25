// Truth: 0
// Nothing shows the containers.
#include <pthread.h>
#include <vector>
struct Task { int count = 0; pthread_t thread{}; };
static Task task;
static std::vector<void*> v0, v1, v2, v3;
void other();
static pthread_t spare;
static int shared;
static void* idle(void* x) { return x; }
static void* writer(void*) { other(); task.count = 1; shared += 1; return nullptr; }
int main()
{
    v0.push_back(&task); v1.push_back(&v0[0]); v2.push_back(&v1[0]); v3.push_back(&v2[0]); 
    pthread_create(&spare, nullptr, idle, nullptr); pthread_create(&task.thread, nullptr, writer, nullptr);
    pthread_join(task.thread, nullptr); pthread_join(spare, nullptr); return shared;
}
