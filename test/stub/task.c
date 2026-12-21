#include "game/system.h"

// no threads in the tests: the callers do the work themselves

system_task *system_task_start(void (*work)(void *data), void *data)
{
    (void) work;
    (void) data;
    return 0;
}

int system_task_finished(system_task *task)
{
    (void) task;
    return 1;
}

void system_task_wait(system_task *task)
{
    (void) task;
}
