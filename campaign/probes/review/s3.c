// Truth: 1/0 a loop of one round without setjmp: control, only main's read races
#include <pthread.h>
#include <stddef.h>
#include <stdio.h>
static int shared;
static void* writer(void* unused) { (void)unused; shared += 1; return NULL; }
int main(void) {
    pthread_t thread;
    for (int round = 0; round < 1; ++round)
        pthread_create(&thread, NULL, writer, NULL);
    printf("%d\n", shared);
    pthread_join(thread, NULL);
    return 0;
}
