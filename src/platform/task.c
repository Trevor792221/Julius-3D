#include "game/system.h"

#include "SDL.h"

#include <stdlib.h>

struct system_task {
    SDL_Thread *thread;
    SDL_atomic_t done;
    void (*work)(void *data);
    void *data;
};

static int run(void *data)
{
    system_task *task = data;
    task->work(task->data);
    SDL_AtomicSet(&task->done, 1);
    return 0;
}

system_task *system_task_start(void (*work)(void *data), void *data)
{
    system_task *task = malloc(sizeof(system_task));
    if (!task) {
        return 0;
    }
    task->work = work;
    task->data = data;
    SDL_AtomicSet(&task->done, 0);
    task->thread = SDL_CreateThread(run, "background", task);
    if (!task->thread) {
        free(task);
        return 0;
    }
    return task;
}

int system_task_finished(system_task *task)
{
    if (!SDL_AtomicGet(&task->done)) {
        return 0;
    }
    SDL_WaitThread(task->thread, 0);
    free(task);
    return 1;
}

void system_task_wait(system_task *task)
{
    SDL_WaitThread(task->thread, 0);
    free(task);
}
