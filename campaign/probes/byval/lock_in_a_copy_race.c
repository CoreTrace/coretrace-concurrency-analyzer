// Each thread locks its own copy of the mutex: nothing protects shared. Expected: the two increments race.
#include <pthread.h>
#include <stddef.h>

struct Guarded
{
    pthread_mutex_t lock;
    long pad[4];
};

static struct Guarded guarded = {.lock = PTHREAD_MUTEX_INITIALIZER};
static int shared;

static void add(struct Guarded copy)
{
    pthread_mutex_lock(&copy.lock);
    shared += 1;
    pthread_mutex_unlock(&copy.lock);
}

static void* writer(void* argument)
{
    (void)argument;
    add(guarded);
    return NULL;
}

int main(void)
{
    pthread_t first;
    pthread_t second;
    pthread_create(&first, NULL, writer, NULL);
    pthread_create(&second, NULL, writer, NULL);
    pthread_join(first, NULL);
    pthread_join(second, NULL);
    return 0;
}
