// SPDX-License-Identifier: Apache-2.0
// The other unit of the project calls serve once more, once main has returned (#241, #267).
int serve(void);

__attribute__((destructor)) static void at_exit(void)
{
    serve();
}
