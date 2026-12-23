// Truth: 0/0
#include <pthread.h>
#include <signal.h>
#include <stdlib.h>
#include <unistd.h>
void on_click(void (*run)(void* data), void* data);
void on_quit(void (*run)(void* data), void* data);
void run_loop(void);
void post(int value);
static int shared;
struct Operations { int (*begin)(void); int (*end)(void); };
static struct Task { int count; pthread_t thread; } task;
static void* work(void* argument) { (void)argument; post(1); shared += 1; return NULL; }
static int begin(void) { return pthread_create(&task.thread, NULL, work, NULL); }
static int end(void) { pthread_join(task.thread, NULL); return shared; }
const struct Operations module_operations = {begin, end};
