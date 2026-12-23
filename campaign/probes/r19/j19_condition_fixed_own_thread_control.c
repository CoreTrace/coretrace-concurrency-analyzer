// As j18 without setjmp: the loop is left after one run whatever n: one writer, joined.
// Truth: no race, no missing join.
#include <pthread.h>
#include <stddef.h>
static int shared;
static void* writer(void* a) { (void)a; shared += 1; return NULL; }
int main(int argc, char** argv)
{
    (void)argv;
    pthread_t handle;
    int n = argc;
    for (int round = 0; round < 3; ++round)
    {
        pthread_create(&handle, NULL, writer, NULL);
        if (n == 0)
            break;
        if (n == 0)
            continue;
        break;
    }
    pthread_join(handle, NULL);
    return shared;
}
