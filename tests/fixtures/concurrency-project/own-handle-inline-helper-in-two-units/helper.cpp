// SPDX-License-Identifier: Apache-2.0
// The other unit: it uses its own copy of work, on two objects (#241).
#include "entries.hpp"

void run_helper()
{
    Task mine = {};
    Task theirs = {};
    pthread_create(&mine.spare, nullptr, idle, nullptr);
    work(&mine, &theirs, rewriting);
    pthread_join(mine.spare, nullptr);
}
