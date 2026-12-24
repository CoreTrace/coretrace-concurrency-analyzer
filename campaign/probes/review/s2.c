// Truth: 2/1 the handle is filled twice, joined once: the first writer still runs at the read
#include <pthread.h>
#include <setjmp.h>
#include <stddef.h>
#include <stdio.h>
static jmp_buf again;
static int shared;
static volatile int started;
static void* writer(void* unused) { (void)unused; shared += 1; return NULL; }
int main(void) {
    pthread_t thread;
    for (int round = 0; round < 1; ++round) {
        setjmp(again);
        pthread_create(&thread, NULL, writer, NULL);
        started += 1;
        if (started < 2)
            longjmp(again, 1);
    }
    pthread_join(thread, NULL);
    printf("%d\n", shared);
    return 0;
}
