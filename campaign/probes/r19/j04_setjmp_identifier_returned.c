// start creates two writers, coming back by longjmp, and returns the last identifier only.
// Truth: writer/writer and main's read against the first writer: 2 races, 1 missing join.
#include <pthread.h>
#include <setjmp.h>
#include <stddef.h>
static jmp_buf env;
static int shared;
static void* writer(void* a) { (void)a; shared += 1; return NULL; }
static pthread_t start(void)
{
    pthread_t identifier;
    int n = setjmp(env);
    pthread_create(&identifier, NULL, writer, NULL);
    if (n < 1)
        longjmp(env, 1);
    return identifier;
}
int main(void)
{
    pthread_t identifier = start();
    pthread_join(identifier, NULL);
    return shared;
}
