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
static void begin(void) { pthread_create(&task.thread, NULL, work, NULL); }
static void end(void) { pthread_join(task.thread, NULL); post(shared); }
static void (*const commands[])(void) = {begin, end};
int main(void) { commands[0](); commands[1](); return 0; }
