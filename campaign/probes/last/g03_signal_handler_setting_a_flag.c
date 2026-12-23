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
static struct { int count; pthread_t thread; } task;
static volatile sig_atomic_t stop;
static void interrupted(int number) { (void)number; stop = 1; }
static void* work(void* argument) { (void)argument; while (!stop) post(1); shared += 1; return NULL; }
int main(void) { signal(SIGINT, interrupted); pthread_create(&task.thread, NULL, work, NULL); pthread_join(task.thread, NULL); return shared; }
