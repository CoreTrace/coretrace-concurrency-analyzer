// run() harness: one run of start after a setjmp used for errors; the thread keeps its handle
// in the first run. Truth: no race; idle never joined.
#include <pthread.h>
#include <setjmp.h>
#include <stddef.h>
static jmp_buf env;
static int shared;
static pthread_t task, other;
static void* idle(void* a) { (void)a; return NULL; }
static void* writer(void* a) { (void)a; pthread_create(&other, NULL, idle, NULL); shared += 1; return NULL; }
static void start(void) { pthread_create(&task, NULL, writer, &task); }
static void run(void)
{
    if (setjmp(env) != 0)
        return;
    start();
}
int main(void)
{
    run();
    pthread_join(task, NULL);
    shared += 1;
    return 0;
}
