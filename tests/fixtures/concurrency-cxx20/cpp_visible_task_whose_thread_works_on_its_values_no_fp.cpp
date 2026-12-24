// SPDX-License-Identifier: Apache-2.0
// Other units may name the task. The writer assigns two numbers from a tuple, puts one at the start
// of a list, looks for another and multiplies complex numbers: none of this runs code of another
// unit. main's join ends the writer before main reads shared (#241, #267).
// Expected: no data race and no missing join.
#include <algorithm>
#include <complex>
#include <pthread.h>
#include <tuple>
#include <vector>

struct Task
{
    int count = 0;
    pthread_t thread{};
};

Task task;
static int first;
static int second;
static std::vector<int> numbers;
static int shared;

static void* writer(void* argument)
{
    std::tie(first, second) = std::make_tuple(1, 2);
    numbers.insert(numbers.begin(), first);
    numbers.erase(std::remove(numbers.begin(), numbers.end(), second), numbers.end());
    std::complex<double> value(1.0, 2.0);
    value *= value;
    task.count = std::find(numbers.begin(), numbers.end(), 1) != numbers.end() ? 1 : static_cast<int>(value.real());
    shared += 1;
    return argument;
}

int main()
{
    pthread_create(&task.thread, nullptr, writer, nullptr);
    pthread_join(task.thread, nullptr);
    return shared;
}
