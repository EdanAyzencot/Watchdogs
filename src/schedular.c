/************************************************************
* Author - Edan Ayzencot                                    *
* Date - 17/08/2025                                         *
* Reviewer - liad amor                                      *
*************************************************************/

/*==============================================================================
  schedular.c — Priority-queue–based task scheduler (C89)
  ------------------------------------------------------------------------------
  Purpose:
    Execute user-supplied callbacks at scheduled times using a priority queue
    ordered by the next run time. Supports one-shot and periodic tasks.

  Data & ownership model:
    - struct scheduler { pqueue_t *pq; int stop_flag; }
    - The scheduler owns the task objects once enqueued:
        * Periodic task on success: rescheduled & re-enqueued.
        * One-shot or on failure: destroyed by the scheduler.
        * SchedulerClear()/Destroy(): drains queue and destroys every task.

  Timekeeping model:
    - Uses wall-clock seconds via time() → cast to size_t (NowSeconds()).
    - SleepUntil(): blocking sleep until target absolute second (uses sleep()).
    
  Error handling & cleanup:
    - Allocation or enqueue failures cause a nonzero status; loop exits cleanly.
    - On nonzero status, remaining tasks are drained & destroyed before return.
    - SchedulerTaskAdd() clamps negative delays to 0 and guards size_t overflow
      when computing first_run = now + delay.

  UID-based operations:
    - SchedulerTaskRemove(): uses PQErase(MatchTaskByUID, &uid) and destroys
      the removed task if found.
    - Comparator tie-breaking also relies on UID’s counter.

==============================================================================*/


#include <assert.h>   /* assert */
#include <stddef.h>   /* size_t */
#include <stdlib.h>   /* malloc, free, NULL */
#include <stdint.h>   /* SIZE_MAX */
#include <time.h>     /* time */

#include <unistd.h>   /* sleep */

#include "schedular.h" /* header declartions */

#include "task.h"      /* TaskCreate, TaskDestroy, TaskRun, NextTaskRun,
                          TaskInterval, BumpTaskNextRun, GetTaskUID, TaskCompareNextRun */

#include "uid.h"       /* GetBadUID, IsSameUID */

#include "PQ.h"        /* PQCreate, PQDestroy, PQEnqueue, PQDequeue,
                          PQPeek, PQIsEmpty, PQSize, PQErase */

/*============================== Types =======================================*/

struct scheduler
{
    pqueue_t *pq;
    int stop_flag; /* 0 = running, 1 = requested stop */
};

/*============================ Declarations ==================================*/

/* time helpers */
static size_t NowSeconds(void);
static void SleepUntil(size_t target_abs_sec);

/* pq helpers */
static int CmpTaskByTime(const void *task1, const void *task2);
static int MatchTaskByUID(const void *data, const void *key);

/* task helpers */
static void DestroyTask(task_t *task);
static void DrainAndDestroyAll(pqueue_t *pq);

/*============================== Helpers =====================================*/

static size_t NowSeconds(void)
{
    time_t t = time(NULL);
    if (t == (time_t)-1)
    {
        return 0;
    }
    return (size_t)t;
}

static void SleepUntil(size_t target_abs_sec)
{
    size_t now = NowSeconds();

    while (target_abs_sec > now)
    {
        unsigned int delta = (unsigned int)(target_abs_sec - now);
        if (delta == 0U)
        {
            /* nothing to sleep */
            return;
        }
        sleep(delta);
        now = NowSeconds();
    }
}

static void DestroyTask(task_t *task)
{
    if (NULL != task)
    {
        TaskDestroy(task);
    }
}

static int CmpTaskByTime(const void *task1, const void *task2)
{
    const task_t *t1 = (const task_t *)task1;
    const task_t *t2 = (const task_t *)task2;
    return TaskCompareNextRun(t1, t2);
}

static int MatchTaskByUID(const void *data, const void *key)
{
    const task_t *t = (const task_t *)data;
    const uuid_t *want = (const uuid_t *)key;
    return IsSameUID(GetTaskUID(t), *want);
}

static void DrainAndDestroyAll(pqueue_t *pq)
{
    task_t *task = NULL;
    assert(NULL != pq);

    while (!PQIsEmpty(pq))
    {
        task = (task_t *)PQPeek(pq);
        PQDequeue(pq);
        if (task != NULL)
        {
            DestroyTask(task);
        }
    }
}

/*=============================== IMPLEMENTATION ========================================*/

scheduler_t *SchedulerCreate(void)
{
    scheduler_t *sched = (scheduler_t *)malloc(sizeof(*sched));
    if (NULL == sched)
    {
        return NULL;
    }

    sched->pq = PQCreate(CmpTaskByTime);
    if (NULL == sched->pq)
    {
        free(sched);
        return NULL;
    }

    sched->stop_flag = 0;
    return sched;
}

void SchedulerDestroy(scheduler_t* sched)
{
    assert(NULL != sched);
    DrainAndDestroyAll(sched->pq);
    PQDestroy(sched->pq);
    free(sched);
}

uuid_t SchedulerTaskAdd(scheduler_t* sched,
                        size_t time_to_execute, 
                        size_t interval_in_sec, 
                        task_cb_t task_cb,
                        void* param)
{
    uuid_t bad_uid = GetBadUID();
    task_t* task = NULL;
    size_t now_abs = 0;
    size_t first_run = 0;
    size_t delay = 0;

    if (NULL == sched || NULL == task_cb)
    {
        return bad_uid;
    }

    /* Defensive clamp: if caller passed a negative literal that became huge */
    
    if (0 > (long)time_to_execute)
    {
        time_to_execute = 0;
    }

    now_abs = NowSeconds();
    delay   = time_to_execute;

    if (delay > (SIZE_MAX - now_abs))  /* Overflow guard for now_abs + delay */
    {
        return bad_uid;
    }

    first_run = now_abs + delay;

    task = TaskCreate(task_cb, param, interval_in_sec, first_run);
    if (NULL == task)
    {
        return bad_uid;
    }

    /* 0 = success */
    if (0 != PQEnqueue(sched->pq, (void*)task))
    {
        TaskDestroy(task);
        return bad_uid;
    }

    return GetTaskUID(task);
}

int SchedulerTaskRemove(scheduler_t* sched, uuid_t uid)
{
    task_t *removed = NULL;

    if (NULL == sched)
    {
        return 1;
    }

    removed = (task_t*)PQErase(sched->pq, MatchTaskByUID, &uid);
    if (NULL == removed)
    {
        return 1;
    }

    TaskDestroy(removed);
    return 0;
}

int SchedulerRun(scheduler_t* sched)
{
    int sched_done = 0;
    int task_status = 0; /* last task status - 0 means OK */

    assert(NULL != sched);
    sched->stop_flag = 0;

    while (!sched_done)
    {
        int empty = PQIsEmpty(sched->pq);
        if (sched->stop_flag || empty)
        {
            sched_done = 1;
        }
        else
        {
            task_t* task = (task_t*)PQPeek(sched->pq);
            if (task == NULL)
            {
                sched_done = 1;
            }
            else
            {
                const size_t next_run = NextTaskRun(task);
                const size_t now = NowSeconds();

                if (next_run > now)
                {
                    SleepUntil(next_run);
                }

                PQDequeue(sched->pq);
                task_status = TaskRun(task);

                if (0 != task_status)
                {
                    TaskDestroy(task); /* on failure: destroy the task and exit the loop cleanly. 
                                          We'll drain any remaining tasks after the loop */
                    sched_done = 1;
                }
                else if (0 < TaskInterval(task))
                {
                    BumpTaskNextRun(task);  /* periodic: update next-run and re-enqueue */
                    if (0 != PQEnqueue(sched->pq, (void*)task))
                    {
                        TaskDestroy(task);
                        task_status = -1;
                        sched_done = 1;
                    }
                }
                else
                {
                    /* one-shot */
                    TaskDestroy(task);
                }
            }
        }
    }

    if (0 != task_status) /* If a failure occurred, drain outside the loop and return the status. */
    {
        DrainAndDestroyAll(sched->pq);
        return task_status;
    }

    return 0;
}

void SchedulerStop(scheduler_t* sched)
{
    assert(NULL != sched);
    sched->stop_flag = 1;
}

size_t SchedulerSize(const scheduler_t* sched)
{
    return (NULL != sched) ? PQSize(sched->pq) : (size_t)0;
}

int SchedulerIsEmpty(const scheduler_t* sched)
{
    assert(NULL != sched);
    return PQIsEmpty(sched->pq) ? 1 : 0;
}

void SchedulerClear(scheduler_t* sched)
{
    assert(NULL != sched);
    DrainAndDestroyAll(sched->pq);
}

