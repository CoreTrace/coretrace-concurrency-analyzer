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
static pthread_t worker;
static void* work(void* argument) { (void)argument; post(1); shared += 1; return NULL; }
static void clicked(void* data) { (void)data; post(2); }
int main(void) { on_click(clicked, NULL); pthread_create(&worker, NULL, work, NULL); pthread_join(worker, NULL); return shared; }
