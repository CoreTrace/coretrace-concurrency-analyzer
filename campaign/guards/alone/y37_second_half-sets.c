// Truth: 1
#include <pthread.h>
struct pair { int first; int second; };
static union { struct { long number; pthread_t thread; } task; struct pair pairs[4]; } slot;
static int shared;
static void* writer(void* a) { for (int i = 0; i < 4; ++i) slot.pairs[i].second = 0; shared += 1; return a; }
int main(void) { pthread_create(&slot.task.thread, 0, writer, 0); pthread_join(slot.task.thread, 0); return shared; }
