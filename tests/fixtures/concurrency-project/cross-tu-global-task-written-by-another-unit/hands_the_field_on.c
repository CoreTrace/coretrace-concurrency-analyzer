// SPDX-License-Identifier: Apache-2.0
// step hands the field on to a function a third unit defines: nothing tells what that one writes
// past it (#241, #267).
void step_further(int* count);

void step(int* count)
{
    step_further(count);
}
