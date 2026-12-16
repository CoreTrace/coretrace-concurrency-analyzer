// SPDX-License-Identifier: Apache-2.0
// This unit hands work two objects, and starts no thread: the thread installs a handle in the
// other one, and the join in work waits for it (#241).
#include "task.h"

void run_other(void)
{
    struct Task mine = {0};
    struct Task theirs = {0};
    theirs.spare = pthread_self();
    work(&mine, &theirs);
}
