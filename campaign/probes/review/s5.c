// Truth: 2/1 the same as s4, the helper returning the identifier
#include <pthread.h>
#include <setjmp.h>
#include <stddef.h>
#include <stdio.h>
static jmp_buf again;
static int shared;
static volatile int started;
static void* writer(void* unused) { (void)unused; shared += 1; return NULL; }
static pthread_t launch(void) { pthread_t thread; pthread_create(&thread, NULL, writer, NULL); return thread; }
int main(void) {
    pthread_t thread;
    for (int round = 0; round < 1; ++round) {
        setjmp(again);
        thread = launch();
        started += 1;
        if (started < 2)
            longjmp(again, 1);
    }
    pthread_join(thread, NULL);
    printf("%d\n", shared);
    return 0;
}
