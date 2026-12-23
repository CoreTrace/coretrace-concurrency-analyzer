// Truth: serve's join waits for the second writer, whose identifier replaced the first one's: main's
// read of shared races with the first writer, and the two writers race.
#include <pthread.h>
#include <stddef.h>
struct Task { int rounds; pthread_t thread; };
static int shared;
static void* writer(void* argument) { (void)argument; shared += 1; return NULL; }
static void* other_writer(void* argument) { (void)argument; shared += 2; return NULL; }
static void serve(struct Task* first, struct Task* second)
{
    pthread_create(&first->thread, NULL, writer, NULL);
    pthread_create(&second->thread, NULL, other_writer, NULL);
    pthread_join(first->thread, NULL);
}
int main(void)
{
    struct Task task = {0};
    serve(&task, &task);
    return shared;
}
