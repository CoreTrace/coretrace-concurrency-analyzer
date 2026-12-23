#include <pthread.h>
static int shared;
static void *writer(void *arg) {
    shared++;
    return arg;
}
int main(int argc, char **argv) {
    int i = 0;
    if (argc > 1) goto bump;
    goto check;
bump:
    ++i;
check:
    if (i < 2) goto bump;
    pthread_t id;
    pthread_create(&id, NULL, writer, NULL);
    pthread_join(id, NULL);
    return shared;
}
