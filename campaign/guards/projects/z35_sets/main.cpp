// Truth: 1
#include <pthread.h>
struct Task { int count = 0; pthread_t thread{}; };
Task task; pthread_t spare; static int shared;
void go();
static void* idle(void* a) { return a; }
static void* writer(void* a) { go(); shared += 1; return a; }
int main() { pthread_create(&spare, nullptr, idle, nullptr); pthread_create(&task.thread, nullptr, writer, nullptr); pthread_join(task.thread, nullptr); pthread_join(spare, nullptr); return shared; }
