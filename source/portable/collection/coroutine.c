#ifdef __3DS__
/* coroutine.c - see coroutine.h.  The function runs in a thread of its own, which exists all the time.  A computer without threads
 * needs another version of this file. */
#include <pthread.h>
#include <3ds.h>
#include <stdlib.h>
#include <setjmp.h>
#include "coroutine.h"

enum Side { PROGRAM, FUNCTION };

static Handle turns[2];

static void (*function_to_run)(void);         /* 0: none */
static int stopping, ending;
static jmp_buf end_of_function;

static pthread_t thread;
static int thread_exists;

static void give_turn_to(enum Side side)
{
    if (R_FAILED(svcSignalEvent(turns[side]))) abort();
}

static void wait_for_turn_of(enum Side side)
{
    if (R_FAILED(svcWaitSynchronization(turns[side], U64_MAX))) abort();
}
static void *run_functions(void *nothing)
{
    for (wait_for_turn_of(FUNCTION); !ending; wait_for_turn_of(FUNCTION)) {
        if (!setjmp(end_of_function))
            function_to_run();
        function_to_run = 0;
        give_turn_to(PROGRAM);
    }
    return nothing;
}

void coroutine_start(void (*function)(void))
{
    enum { STACK = 0x20000 };                 /* some systems give a thread very little */
    pthread_attr_t with_room;

    coroutine_stop();
    if (!thread_exists) {
        if (R_FAILED(svcCreateEvent(&turns[PROGRAM], RESET_ONESHOT))) abort();
        if (R_FAILED(svcCreateEvent(&turns[FUNCTION], RESET_ONESHOT))) abort();
        pthread_attr_init(&with_room);
        pthread_attr_setstacksize(&with_room, STACK);
        thread_exists = !pthread_create(&thread, &with_room, run_functions, 0);
        pthread_attr_destroy(&with_room);
        if (!thread_exists) {
            svcCloseHandle(turns[PROGRAM]);
            svcCloseHandle(turns[FUNCTION]);
        }
    }
    if (!thread_exists)
        return;
    function_to_run = function;
    coroutine_go_on();
}

void coroutine_go_on(void)
{
    if (function_to_run) {
        give_turn_to(FUNCTION);
        wait_for_turn_of(PROGRAM);
    }
}

int coroutine_waits(void)
{
    return function_to_run != 0;
}

void coroutine_stop(void)
{
    stopping = 1;
    coroutine_go_on();
    stopping = 0;
}

void coroutine_end(void)
{
    coroutine_stop();
    if (!thread_exists)
        return;
    ending = 1;
    give_turn_to(FUNCTION);
    pthread_join(thread, 0);
    svcCloseHandle(turns[PROGRAM]);
    svcCloseHandle(turns[FUNCTION]);
    ending = thread_exists = 0;
}

void coroutine_wait(void)
{
    give_turn_to(PROGRAM);
    wait_for_turn_of(FUNCTION);
    if (stopping)
        longjmp(end_of_function, 1);
}

#else
/* coroutine.c - see coroutine.h.  The function runs in a thread of its own, which exists all the time.  A computer without threads
 * needs another version of this file. */
#include <pthread.h>
#include <setjmp.h>
#include "coroutine.h"

enum Side { PROGRAM, FUNCTION };

static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t turn_has_changed = PTHREAD_COND_INITIALIZER;
static enum Side turn = PROGRAM;

static void (*function_to_run)(void);         /* 0: none */
static int stopping, ending;
static jmp_buf end_of_function;

static pthread_t thread;
static int thread_exists;

static void give_turn_to(enum Side side)
{
    pthread_mutex_lock(&lock);
    turn = side;
    pthread_cond_broadcast(&turn_has_changed);
    pthread_mutex_unlock(&lock);
}

static void wait_for_turn_of(enum Side side)
{
    pthread_mutex_lock(&lock);
    while (turn != side)
        pthread_cond_wait(&turn_has_changed, &lock);
    pthread_mutex_unlock(&lock);
}

static void *run_functions(void *nothing)
{
    for (wait_for_turn_of(FUNCTION); !ending; wait_for_turn_of(FUNCTION)) {
        if (!setjmp(end_of_function))
            function_to_run();
        function_to_run = 0;
        give_turn_to(PROGRAM);
    }
    return nothing;
}

void coroutine_start(void (*function)(void))
{
    enum { STACK = 0x20000 };                 /* some systems give a thread very little */
    pthread_attr_t with_room;

    coroutine_stop();
    if (!thread_exists) {
        pthread_attr_init(&with_room);
        pthread_attr_setstacksize(&with_room, STACK);
        thread_exists = !pthread_create(&thread, &with_room, run_functions, 0);
        pthread_attr_destroy(&with_room);
    }
    if (!thread_exists)
        return;
    function_to_run = function;
    coroutine_go_on();
}

void coroutine_go_on(void)
{
    if (function_to_run) {
        give_turn_to(FUNCTION);
        wait_for_turn_of(PROGRAM);
    }
}

int coroutine_waits(void)
{
    return function_to_run != 0;
}

void coroutine_stop(void)
{
    stopping = 1;
    coroutine_go_on();
    stopping = 0;
}

void coroutine_end(void)
{
    coroutine_stop();
    if (!thread_exists)
        return;
    ending = 1;
    give_turn_to(FUNCTION);
    pthread_join(thread, 0);
    turn = PROGRAM;
    ending = thread_exists = 0;
}

void coroutine_wait(void)
{
    give_turn_to(PROGRAM);
    wait_for_turn_of(FUNCTION);
    if (stopping)
        longjmp(end_of_function, 1);
}

#endif
