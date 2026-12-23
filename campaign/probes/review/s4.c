// Truth: 2/1 the same as s2 with the creation in a helper called once per round
#include <pthread.h>
#include <setjmp.h>
#include <stddef.h>
#include <stdio.h>
static jmp_buf again;
static int shared;
static volatile int started;
static pthread_t thread;
static void* writer(void* unused) { (void)unused; shared += 1; return NULL; }
static void launch(void) { pthread_create(&thread, NULL, writer, NULL); }
int main(void) {
    for (int round = 0; round < 1; ++round) {
        setjmp(again);
        launch();
        started += 1;
        if (started < 2)
            longjmp(again, 1);
    }
    pthread_join(thread, NULL);
    printf("%d\n", shared);
    return 0;
}
