// Truth: 1
#include <pthread.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
struct Task { int count; pthread_t thread; };
static struct Task task;
static int shared;
static int ready;
static pthread_t spare;
static void* idle(void* a) { return a; }
struct Ctx { struct Task* t; };
static void copy(struct Ctx* to, const struct Ctx* from) { *to = *from; }
static void* writer(void* argument) { struct Task* mine = argument; (void)mine; struct Ctx c = {&task}, d; void (*f)(struct Ctx*, const struct Ctx*) = copy; f(&d, &c); d.t->thread = spare; shared += 1; return argument; }
int main(int argc, char** argv) { ready = argc; (void)argv; pthread_create(&spare, 0, idle, 0); pthread_create(&task.thread, 0, writer, &task); pthread_join(task.thread, 0); return shared; }
