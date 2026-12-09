// SPDX-License-Identifier: Apache-2.0
// The strong body the program runs: it leaves the thread joinable.
void* worker(void* argument)
{
    return argument;
}
