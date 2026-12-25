#include <pthread.h>
static int shared;
static void *writer(void *arg) {
    shared++;
    return arg;
}
int main(int argc, char **argv) {
    pthread_t id;
    pthread_create(&id, NULL, writer, NULL);
    pthread_join(id, NULL);
    return shared;
}
