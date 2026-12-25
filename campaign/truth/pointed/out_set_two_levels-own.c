// Truth: 0
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include <stdatomic.h>
struct Task { int count; pthread_t thread; };
static struct Task task;
static int shared;
static pthread_once_t once = PTHREAD_ONCE_INIT;
static int ready;
static pthread_t spare;
void other(void);
static void* idle(void* a) { return a; }
static void init(void) { ready = 1; }
static void more(void) { ready = 2; }
static void moves(void) { pthread_create(&spare, 0, idle, 0); task.thread = spare; }
static void (*hook)(void) = init;
static void put(void (*f)(void)) { hook = f; }
void set(void (*f)(void)) { put(f); }
static void* writer(void* argument) { hook(); shared += 1; return argument; }
int main(int argc, char** argv) { ready = argc; (void)argv; set(more); pthread_create(&task.thread, 0, writer, 0); pthread_join(task.thread, 0); return shared; }
