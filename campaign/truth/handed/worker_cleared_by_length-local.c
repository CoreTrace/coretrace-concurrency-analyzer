// Truth: 1
#include <pthread.h>
#include <stddef.h>
#include <string.h>
union Slot { pthread_t thread; char bytes[sizeof(pthread_t)]; };
struct Worker { int count; int done; pthread_t thread; char name[8]; };
struct Pool { int size; struct Worker workers[4]; pthread_t threads[4]; union Slot slot; int results[4]; };
static struct Worker crew[4];
static pthread_mutex_t guard = PTHREAD_MUTEX_INITIALIZER;
static int shared;
static pthread_t spare;
static void* idle(void* argument) { return argument; }
static struct { pthread_t thread; int cells[2][4]; } grid;
static void mark(struct Worker* one) { one->done = 1; }
static void replace(struct Worker* one) { one->thread = spare; }
static void put(pthread_t* one) { *one = spare; }
static void wipe(struct Worker* one) { memset(&one->done, 0, sizeof *one - offsetof(struct Worker, done)); }
static void copy(char* to, const char* from, size_t n) { memcpy(to, from, n); }
static void called(char* name) { strcpy(name, "ab"); }
static void clear(void* at, size_t n) { memset(at, 0, n); }
static void fill(char* at, int n) { for (int i = 0; i < n; ++i) at[i] = 1; }
static void back(char* name) { struct Worker* one = (struct Worker*)(void*)(name - offsetof(struct Worker, name)); one->thread = spare; }
static void* writer(void* argument)
{
    struct Pool* mine = argument;
    pthread_mutex_lock(&guard);
    size_t n = sizeof(struct Worker); n += (size_t)(mine->size & 1) * 0; memset(&mine->workers[mine->size & 3], 0, n);
    pthread_mutex_unlock(&guard);
    shared += 1;
    return NULL;
}
int main(void)
{
    struct Pool pool = {0};
    pthread_create(&spare, NULL, idle, NULL);
    pthread_create(&pool.workers[0].thread, NULL, writer, &pool);
    pthread_mutex_lock(&guard);
    pthread_t started = pool.workers[0].thread;
    pthread_mutex_unlock(&guard);
    pthread_join(started, NULL);
    pthread_join(spare, NULL);
    return shared;
}
