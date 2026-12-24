#include <pthread.h>
#include <stddef.h>

static int shared;

static void* writer(void* argument)
{
    (void)argument;
    shared += 1;
    return NULL;
}

static pthread_t start(void)
{
    pthread_t identifier;
    pthread_create(&identifier, NULL, writer, NULL);
    return identifier;
}

int main(int argc, char **argv)
{
    pthread_t identifier;
    identifier = start();
    pthread_join(identifier, NULL);
    return shared;
}
