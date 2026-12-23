// SPDX-License-Identifier: Apache-2.0
// Each writer hands parts of its own task to the C++ library: it prints and copies a text, or fills
// a string, a vector and a map. The library works on the part it is handed and on what that part
// owns, and on nothing else of the task: no writer changes a handle, and main's joins end them
// before main reads printed and filled (#241, #267).
// Expected: no data race and no missing join.
#include <iostream>
#include <map>
#include <pthread.h>
#include <sstream>
#include <string>
#include <vector>

struct Task
{
    int count = 0;
    std::string text = "a";
    std::vector<int> values;
    std::map<std::string, int> seen;
    pthread_t thread{};
};

static Task printer;
static Task filler;
static int printed;
static int filled;

static void* print(void* argument)
{
    static_cast<void>(argument);
    std::ostringstream line;
    line << printer.text << printer.count;
    std::cout << line.str() << printer.text << "\n";
    printed += 1;
    return nullptr;
}

static void* fill(void* argument)
{
    static_cast<void>(argument);
    filler.text += "b";
    filler.values.push_back(filler.count);
    filler.seen["a"] = 1;
    filled += 1;
    return nullptr;
}

int main()
{
    pthread_create(&printer.thread, nullptr, print, nullptr);
    pthread_create(&filler.thread, nullptr, fill, nullptr);
    pthread_join(printer.thread, nullptr);
    pthread_join(filler.thread, nullptr);
    return printed + filled;
}
