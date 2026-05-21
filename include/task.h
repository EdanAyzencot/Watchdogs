/************************************************************
* Author - Edan Ayzencot                                    *
* Date - 17/08/2025                                         *
* Reviewer - liad amor                                      *
*************************************************************/

#ifndef __TASK_H__
#define __TASK_H__

#include <time.h> /* time */
#include <stddef.h> /* size_t */

#include "uid.h" /* uuid_t */

typedef struct task task_t;

/* (*task_cb_t)(void* param) - callback signature 
    @param param - user data passed to the task 
    @return int - user defined status code: 0 success */

typedef int(*task_cb_t)(void* param);

/* TaskCreate - creates a task record 
    @param cb - check callback function pointer (must be non NULL)
           param - user data pointer given to cb (can be NULL)
           interval_in_sec - absolute first run time (epoch seconds)
           first_run_abs - to be bigger than 0, periodic every interval_sec
    @return - a valid task on success, GetTaskBad() if cb == NULL on failure 
    @time complexity - O(1), space complexity - O(1) */ 

task_t* TaskCreate(task_cb_t cb, void* param, int interval_in_sec, time_t first_run_abs);

/*
    TaskDestroy - destroys a task and its owned resources.
    @param t - pointer to task.
    @time complexity - O(1), space complexity - O(1). */

void TaskDestroy(task_t* t);

/* GetTaskBad - returns a senital bad task 
   @param t - pointer to bad task, uid should also be a bad uid accordingly 
   @return - a valid task on success, GetTaskBad() if cb == NULL on failure 
   @time complexity - O(1), space complexity - O(1) */

task_t* GetTaskBad(void);

/* TaskIsBad - checks if task is a bad task  
   @param t - none
   @return - 0 on success, 1 on failure 
   @time complexity - O(1), space complexity - O(1) */
   
int TaskIsBad(task_t* t);

/* TaskRun - Start's the task call back with the stored param from TaskCreate 
   @param t - Pointer to task (valid task)
   @return - Callback's return value 
   @time complexity - O(1), space complexity - O(1) */

int TaskRun(task_t* t);

/* BumpTaskNextRun - adds task's interval to it's next run time, if (interval>0). one shots will not be changed 
   @param t - Pointer to task
   @return - none
   @time complexity - O(1), space complexity - O(1) */

void BumpTaskNextRun(task_t* t);

/* NextTaskRun - returns the absolute next runtime 
   @param t - Const pointer to task
   @return - absolute next runtime
   @time complexity - O(1), space complexity - O(1) */

time_t NextTaskRun(const task_t* t);

/* GetTaskUID - returns the task's uid by value 
   @param t - Const pointer to task
   @return - task's uid
   @time complexity - O(1), space complexity - O(1) */

uuid_t GetTaskUID(const task_t* t);

/* TaskRescheduleFromNow - sets next_run(now + interval if periodic)
    @params - t: pointer to task.
              now: current absolute time.
    @time complexity - O(1), space complexity - O(1) */

void TaskRescheduleFromNow(task_t* t, time_t time_now);

/*
    TaskCompareNextRun - compares two tasks by next_run (earlier first).
    @params task1 - pointer to task1.
            task2 - pointer to task2.
    @return - negative if a earlier than task2, positive if a later than task1,
              0 if equal.
    @time complexity - O(1), space complexity - O(1) */

int TaskCompareNextRun(const task_t* task1, const task_t* task2);

/*
    TaskSetParam - replaces the user parameter pointer
    @params t - pointer to task.
            param - new user pointer (may be NULL)
    @return - none
    @time complexity - O(1), space complexity - O(1). */

void TaskSetParam(task_t* t, void* param);

/*
    TaskParam - returns the current user parameter pointer.
    @params t - pointer to task.
    @return - user param pointer (can be NULL).
    @time complexity - O(1), space complexity - O(1). */
    
void *TaskParam(const task_t* t);

/*
    TaskInterval - returns the interval in seconds.
    @params t - pointer to task.
    @return - if one-shot, or not.
    @time complexity - O(1), space complexity - O(1). */
int TaskInterval(const task_t* t);

/*
    TaskSetInterval sets the interval, combined with TaskRescheduleFromNow as needed.
    @params t - pointer to task.
            interval_sec - new interval.
    @time complexity - O(1), space complexity - O(1). */

void TaskSetInterval(task_t* t, int interval_sec);


#endif /* __TASK_H__ */







