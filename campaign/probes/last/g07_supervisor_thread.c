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
static struct Task { int count; pthread_t thread; } task;
static void* work(void* argument) { (void)argument; post(1); shared += 1; return NULL; }
static void* supervise(void* argument) { (void)argument; pthread_create(&task.thread, NULL, work, NULL); pthread_join(task.thread, NULL); post(shared); return NULL; }
int main(void) { pthread_t boss; pthread_create(&boss, NULL, supervise, NULL); pthread_join(boss, NULL); return 0; }
