#include <pthread.h>
#include <stddef.h>

static int shared;

static void* writer(void* argument)
{
    (void)argument;
    shared += 1;
    return NULL;
}

static pthread_t start(int count)
{
    (void)count;
    pthread_t identifier;
    pthread_create(&identifier, NULL, writer, NULL);
    pthread_t result = identifier;
    return result;
}

int main(int argc, char **argv)
{
    pthread_t identifier;
    identifier = start(argc);
    pthread_join(identifier, NULL);
    return shared;
}
