// Truth: 1
#include <pthread.h>
static pthread_t thread;
static int shared;
static void* writer(void* x) { shared += 1; return x; }
static void start(void) { pthread_create(&thread, 0, writer, 0); }
static void twice(void) { start(); start(); }
int main(void) { twice(); pthread_join(thread, 0); return shared; }
