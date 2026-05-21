/************************************************************
* Author - Edan Ayzencot                                    *
* Date - 17/08/2025                                         *
* Reviewer - liad amor                                      *
*************************************************************/

#ifndef __SCHEDULER_H__
#define __SCHEDULER_H__

#include <stddef.h> /* size_t */
#include <time.h> /* time() */

#include "uid.h" /* uuid_t */

typedef struct scheduler scheduler_t;

/*
    SchedulerCreate creates a new scheduler and returns it to the user.
    @return - a new scheduler.
    @error - returns NULL if malloc failed. 
    @time complexity - O(1), space complexity - O(1). */
scheduler_t* SchedulerCreate(void);

/*
    SchedulerDestroy destroys the scheduler and frees the allocated memory.
    @param sched - The scheduler.
    @error - unspecified behaviour for NULL scheduler.
    @time complexity - O(n) */
void SchedulerDestroy(scheduler_t* sched);

/*
    SchedulerTaskAdd adds a new task to the given schedule.
    @params: shced - the shcedule adding task to.
            time_to_execute - the offset from the second Run() is started. if time is 0, infinite loop will happen.
            interval_in_sec - if repetetive, the interval in seconds, if isn't repepetive default is 0.
            task_call_back - the task function.
            param - parameter to the call_back function.
    @return - returns a UID to the new added task.
    @error - returns a bad UID if allocation failed.
    @error - if sched is NULL, undefined behavior occurs.
    time complexity - O(n), space complexity - O(1).
*/
uuid_t SchedulerTaskAdd(scheduler_t* sched, size_t time_to_execute, size_t interval_in_sec,
int (*task_call_back)(void* param), void *param);

/*
    SchedulerTaskRemove removes a task by its UID.
    @param sched - the schedule to remove from.
    @param uid - the task's UID.
    @error - if sched is NULL, undefined behavior occurs.
    @return - returns 1 if UID not found in the schedule or already has been removed, and 0 if successfully removed.
    @if bad UID or a UID that already removed from has sent, no operation is done.
    time complexity - O(n), space complexity - O(1).
*/
int SchedulerTaskRemove(scheduler_t* sched, uuid_t uid);

/*
    SchedulerRun runs the schedule and activates the time.
    @param sched - the schedule to run.
    @error - liad never run
    @return - returns 0 for successfully finished, or a task's faliure status.
    time complexity - O(n), space complexity - O(`).
*/
int SchedulerRun(scheduler_t* sched);

/*
    SchedulerStop stops schedule from running.
    @param sched - the schedule to stop.
    @error- if sched is not running
    time complexity - O(1), space complexity - O(1).
*/
void SchedulerStop(scheduler_t* sched);

/*
    SchedulerSize returns the amount of tasks in the given schedule.
    @param sched - the schedule to check in.
    @return - the amount of tasks.
    @error - if sched is NULL, undefined behavior occurs.
    time complexity - O(n), space complexity - O(1).
*/
size_t SchedulerSize(const scheduler_t* sched);

/*
    SchedulerIsEmpty checks if the shcedule is empty.
    @param sched - the schedule to check.
    @return - 1 if not empty, 0 if empty.
    @error- if sched in NULL, undefined behavior occurs.
    time complexity - O(1), space complexity - O(1).
*/
int SchedulerIsEmpty(const scheduler_t* sched);

/*
    SchedulerClear clears all tasks from a given schedule and returns an empty valid schedule.
    @param sched- the scehdule to clear.
    @error - if sched in NULL, undefined behavior occurs.
    time complexity- O(n), space complexity - O(1).
*/
void SchedulerClear(scheduler_t* sched);

#endif /* __SCHEDULER_H__  */

