// SPDX-License-Identifier: Apache-2.0
// step prints, and fills a vector of its own: the C++ library writes what it is handed and what
// that owns (#241, #267).
#include <iostream>
#include <vector>

static std::vector<int> steps;

extern "C" void step()
{
    std::cout << "step " << steps.size() << "\n";
    steps.push_back(1);
}
