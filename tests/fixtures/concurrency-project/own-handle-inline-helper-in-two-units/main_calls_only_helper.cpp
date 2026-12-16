// SPDX-License-Identifier: Apache-2.0
// Unit of main: it calls work only through the other unit's run_helper, and holds no copy of
// work at all (#241).
#include "entries.hpp"

int shared;

void run_helper();

int main()
{
    run_helper();
    return shared;
}
