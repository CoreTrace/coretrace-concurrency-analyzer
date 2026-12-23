// Truth: 1/1 the creation runs twice: longjmp comes back to it within the only round of the loop
#include <pthread.h>
#include <setjmp.h>
#include <stddef.h>
static jmp_buf again;
static int shared;
static volatile int started;
static void* writer(void* unused) { (void)unused; shared += 1; return NULL; }
int main(void) {
    pthread_t threads[2];
    for (int round = 0; round < 1; ++round) {
        setjmp(again);
        pthread_create(&threads[started], NULL, writer, NULL);
        started += 1;
        if (started < 2)
            longjmp(again, 1);
    }
    return 0;
}
