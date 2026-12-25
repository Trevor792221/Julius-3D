#include "game/system.h"

#if defined(__unix__) || defined(__APPLE__)
#include <pthread.h>
#include <stdlib.h>
#include <unistd.h>
#define HAS_THREADS
#endif

#include "stub/task.h"

// no background tasks in the tests: the callers do the work themselves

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

// the drawing is shared by threads as in the game, where there are any

static int threads = 0;

void stub_set_threads(int count)
{
    threads = count < 0 ? 0 : (count > SYSTEM_MAX_THREADS ? SYSTEM_MAX_THREADS : count);
}

#ifdef HAS_THREADS

static struct {
    pthread_mutex_t lock;
    int next;
    int count;
    void (*work)(void *data, int index, int thread);
    void *data;
} pool = { PTHREAD_MUTEX_INITIALIZER, 0, 0, 0, 0 };

static int next_piece(void)
{
    pthread_mutex_lock(&pool.lock);
    int index = pool.next++;
    pthread_mutex_unlock(&pool.lock);
    return index;
}

static void *do_pieces(void *thread)
{
    int index;
    while ((index = next_piece()) < pool.count) {
        pool.work(pool.data, index, (int) (long) thread);
    }
    return 0;
}

int system_parallel_threads(void)
{
    if (!threads) {
        const char *wanted = getenv("DRAWING_THREADS"); // for measuring
        long cores = wanted ? atol(wanted) : sysconf(_SC_NPROCESSORS_ONLN);
        threads = cores < 1 ? 1 : (cores > 4 ? 4 : (int) cores);
    }
    return threads;
}

void system_parallel(int count, void (*work)(void *data, int index, int thread), void *data)
{
    pthread_t helpers[SYSTEM_MAX_THREADS];
    int started = 1;
    pool.next = 0;
    pool.count = count;
    pool.work = work;
    pool.data = data;
    while (started < system_parallel_threads() && !pthread_create(&helpers[started], 0, do_pieces, (void *) (long) started)) {
        started++;
    }
    do_pieces(0);
    for (int i = 1; i < started; i++) {
        pthread_join(helpers[i], 0);
    }
}

#else

int system_parallel_threads(void)
{
    return threads ? threads : 1;
}

void system_parallel(int count, void (*work)(void *data, int index, int thread), void *data)
{
    // as if there were threads: in another order
    for (int i = count - 1; i >= 0; i--) {
        work(data, i, i % system_parallel_threads());
    }
}

#endif
