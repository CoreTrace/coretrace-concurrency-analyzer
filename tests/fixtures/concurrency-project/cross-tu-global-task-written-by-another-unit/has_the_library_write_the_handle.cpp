// SPDX-License-Identifier: Apache-2.0
// step has the C++ library run code that puts another identifier in the handle of main's task
// (#241, #267).
#include <algorithm>
#include <pthread.h>
#include <vector>

struct Task
{
    int count;
    pthread_t thread;
    int rounds;
};

extern Task task;
static std::vector<int> steps{1, 2};
static pthread_t spare;

extern "C" void step()
{
    std::for_each(steps.begin(), steps.end(), [](int) { task.thread = spare; });
}
