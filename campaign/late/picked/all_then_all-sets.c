// Truth: 1
#include <pthread.h>
#include <stdlib.h>
struct Worker { int count; int used; pthread_t thread; };
static pthread_t spare;
static int shared;
static void* idle(void* a) { return a; }
static void* run(void* a) { struct Worker* mine = (struct Worker*)a; mine->thread = spare; shared += 1; return a; }
static struct Worker pool[4];
int main(int argc, char** argv) { pthread_create(&spare, 0, idle, 0); for (int i = 0; i < 4; ++i) pthread_create(&pool[i].thread, 0, run, &pool[i]); for (int i = 0; i < 4; ++i) pthread_join(pool[i].thread, 0); pthread_join(spare, 0); return shared; }
