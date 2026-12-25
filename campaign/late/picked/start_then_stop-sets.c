// Truth: 1
#include <pthread.h>
#include <stdlib.h>
struct Worker { int count; int used; pthread_t thread; };
static pthread_t spare;
static int shared;
static void* idle(void* a) { return a; }
static void* run(void* a) { struct Worker* mine = (struct Worker*)a; mine->thread = spare; shared += 1; return a; }
static struct Worker pool[4];
static void start(int i) { struct Worker* one = &pool[i]; pthread_create(&one->thread, 0, run, one); }
static void stop(int i) { struct Worker* one = &pool[i]; pthread_join(one->thread, 0); }
int main(int argc, char** argv) { pthread_create(&spare, 0, idle, 0); start(argc & 3); stop(argc & 3); pthread_join(spare, 0); return shared; }
