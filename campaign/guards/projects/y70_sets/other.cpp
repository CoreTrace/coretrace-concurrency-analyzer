#include <algorithm>
#include <pthread.h>
#include <vector>
struct Task { int count; pthread_t thread; };
extern Task task;
extern pthread_t spare;
static std::vector<int> values{1, 2, 3};
void refresh() { std::for_each(values.begin(), values.end(), [](int) { task.thread = spare; }); }
