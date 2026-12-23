// start creates one writer after a setjmp used for errors, and returns its identifier.
// Truth: no race, no missing join.
#include <pthread.h>
#include <setjmp.h>
#include <stddef.h>
static jmp_buf env;
static int shared;
static void* writer(void* a) { (void)a; shared += 1; return NULL; }
static pthread_t start(void)
{
    pthread_t identifier;
    if (setjmp(env) != 0)
        return 0;
    pthread_create(&identifier, NULL, writer, NULL);
    return identifier;
}
int main(void)
{
    pthread_t identifier = start();
    pthread_join(identifier, NULL);
    return shared;
}
