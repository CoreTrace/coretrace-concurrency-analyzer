#include <pthread.h>
struct Task { int count; pthread_t thread; };
extern struct Task task;
extern pthread_t* view;
static pthread_t own;
void aim(void) { view = &own; }
