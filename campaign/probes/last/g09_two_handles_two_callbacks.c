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
static pthread_t worker; static pthread_t other; static int apart;
static void* work(void* argument) { (void)argument; post(1); shared += 1; return NULL; }
static void* rest(void* argument) { (void)argument; apart += 1; return NULL; }
static void clicked(void* data) { (void)data; pthread_create(&other, NULL, rest, NULL); pthread_join(other, NULL); }
int main(void) { on_click(clicked, NULL); pthread_create(&worker, NULL, work, NULL); pthread_join(worker, NULL); return shared; }
