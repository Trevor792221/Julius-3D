#include "game/system.h"

#include "SDL.h"

#include <stdint.h>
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

// Threads that share the drawing of one frame. They sleep until there is work.
static struct {
    int threads;        // with the main thread; 0 = not started yet
    SDL_mutex *lock;
    SDL_cond *start;
    SDL_cond *finished;
    unsigned int round; // goes up with every call of system_parallel()
    int open;           // there may be work left in this round
    int busy;           // helpers at work in this round
    SDL_atomic_t next;
    int count;
    void (*work)(void *data, int index, int thread);
    void *data;
} pool;

static void do_pieces(int thread)
{
    int index;
    while ((index = SDL_AtomicAdd(&pool.next, 1)) < pool.count) {
        pool.work(pool.data, index, thread);
    }
}

static int help(void *data)
{
    const int thread = (int) (intptr_t) data;
    unsigned int seen = 0;
    SDL_LockMutex(pool.lock);
    for (;;) {
        while (!pool.open || pool.round == seen) {
            SDL_CondWait(pool.start, pool.lock);
        }
        seen = pool.round;
        pool.busy++;
        SDL_UnlockMutex(pool.lock);
        do_pieces(thread);
        SDL_LockMutex(pool.lock);
        if (--pool.busy == 0) {
            SDL_CondSignal(pool.finished);
        }
    }
    return 0;
}

static void start_threads(void)
{
    pool.threads = 1;
    int wanted = SDL_GetCPUCount();
    if (wanted > SYSTEM_MAX_THREADS) {
        wanted = SYSTEM_MAX_THREADS;
    }
    if (wanted > 4) {
        wanted--; // leave one for the sound and the system
    }
    if (wanted < 2) {
        return;
    }
    pool.lock = SDL_CreateMutex();
    pool.start = SDL_CreateCond();
    pool.finished = SDL_CreateCond();
    if (!pool.lock || !pool.start || !pool.finished) {
        return;
    }
    while (pool.threads < wanted) {
        SDL_Thread *thread = SDL_CreateThread(help, "drawing", (void *) (intptr_t) pool.threads);
        if (!thread) {
            break;
        }
        SDL_DetachThread(thread);
        pool.threads++;
    }
}

int system_parallel_threads(void)
{
    if (!pool.threads) {
        start_threads();
    }
    return pool.threads;
}

void system_parallel(int count, void (*work)(void *data, int index, int thread), void *data)
{
    if (system_parallel_threads() < 2 || count < 2) {
        for (int i = 0; i < count; i++) {
            work(data, i, 0);
        }
        return;
    }
    SDL_LockMutex(pool.lock);
    pool.count = count;
    pool.work = work;
    pool.data = data;
    SDL_AtomicSet(&pool.next, 0);
    pool.round++;
    pool.open = 1;
    SDL_CondBroadcast(pool.start);
    SDL_UnlockMutex(pool.lock);
    do_pieces(0);
    // wait for those still at work; who has not woken up yet is not needed any more
    SDL_LockMutex(pool.lock);
    pool.open = 0;
    while (pool.busy) {
        SDL_CondWait(pool.finished, pool.lock);
    }
    SDL_UnlockMutex(pool.lock);
}
