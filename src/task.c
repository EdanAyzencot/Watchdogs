/************************************************************
* Author - Edan Ayzencot                                    *
* Date - 17/08/2025                                         *
* Reviewer - liad amor                                      *
*************************************************************/

/*==============================================================================
  task.c — Task abstraction for the scheduler (C89)
  ------------------------------------------------------------------------------
  Purpose:
    Encapsulate a scheduled unit of work:
      - A user callback (task_cb_t) and its parameter pointer.
      - Absolute next run time (time_t, epoch seconds).
      - Repeat interval in seconds (<=0 means one-shot).
      - A stable identity (uuid_t from uid.h) for matching/removal/tie-breaking.

  Data model (struct task):
    cb        : function pointer to user callback (must be non-NULL).
    param     : opaque user data passed to cb (can be NULL).
    next_run  : absolute time of next execution (seconds since epoch).
    interval  : periodic or one shot
    uid       : uuid_t (project-defined) with a 'counter' field.

==============================================================================*/

#include <stdlib.h> /* malloc, free, NULL */
#include <assert.h> /* assert */
#include <time.h>   /* time_t */
#include "uid.h"   /* GetUID, GetBadUID, uuid_t */
#include "task.h"  /* Public API declarations for task_t and task_* functions */

struct task
{
    task_cb_t cb;
    void* param;
    time_t next_run;
    int interval;
    uuid_t uid;
};

task_t* TaskCreate(task_cb_t cb, void* param, int interval_in_sec, time_t first_run_abs)
{
   task_t* t = NULL;

   if (NULL == cb) /* callback is required */
   {
      return NULL;
   }

   t = (task_t*)malloc(sizeof(task_t));
   if (NULL == t)       
   {
      return NULL;
   }

   t->cb = cb;
   t->param = param;
   t->interval = interval_in_sec;
   t->next_run = first_run_abs;
   t->uid = GetUID(); /* unique id for erase/match */

   return t;
}

void TaskDestroy(task_t* t)
{
    assert(NULL != t);
    if (NULL != t)
    {
        free(t); /* single allocation */
    }
}

task_t* GetTaskBad(void)
{
     return (task_t*)0;
}

int TaskIsBad(task_t* t)
{
    return (t == (task_t*)0) ? 1 : 0;
}

int TaskRun(task_t* t)
{
    assert(NULL != t);
    assert(NULL != t->cb);
    return t->cb(t->param);
}

void BumpTaskNextRun(task_t* t)
{
    assert(NULL != t);
    if (0 < t->interval) /* periodic only */
    {
        t->next_run = t->next_run + (time_t)t->interval;
    }
}

time_t NextTaskRun(const task_t* t)
{
    assert(NULL != t);
    return t->next_run;
}

uuid_t GetTaskUID(const task_t* t)
{
    assert(NULL != t);
    return t->uid;
}

void TaskRescheduleFromNow(task_t* t, time_t time_now)
{
    assert(NULL != t);
    if (0 < t->interval) /* schedule relative to now */
    {
        t->next_run = time_now + (time_t)t->interval;
    }
}

int TaskCompareNextRun(const task_t* task1, const task_t* task2)
{
    if (NULL == task1 && NULL == task2)
    {
        return 0; 
    }
    if (NULL == task1) 
    { 
        return 1;
    }
    if (NULL == task2)
    { 
        return -1; 
    }

    if (task1->next_run < task2->next_run) 
    { 
        return -1; 
    }
    
    if (task1->next_run > task2->next_run) 
    {
        return 1;
    }

    if (task1->uid.counter < task2->uid.counter) 
    {
        return -1;
    }
    if (task1->uid.counter > task2->uid.counter) 
    {
        return 1;
    }

    return 0;
}

void TaskSetParam(task_t* t, void* param)
{
    assert(NULL != t);
    t->param = param;
}

void* TaskParam(const task_t* t)
{
    assert(NULL != t);
    return t->param;
}

void TaskSetInterval(task_t* t, int interval_sec)
{
    assert(NULL != t);
    t->interval = interval_sec;
}

int TaskInterval(const task_t* t)
{
    assert(NULL != t);
    return t->interval;
}


