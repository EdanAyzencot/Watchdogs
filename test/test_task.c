/************************************************************
* Author - Edan Ayzencot                                    *
* Date - 17/08/2025                                         *
* Reviewer - liad amor                                      *
*************************************************************/

#include <stdio.h> /* print_f */
#include <time.h> /* time */
#include <unistd.h> /* sleep */

#include "uid.h" /* uuid_t */
#include "task.h" /* header declerations */

static int Callback(void* param)
{
    const char* msg = (const char*)param;
    printf("MyCallback executed with param: %s\n", msg);
    return 20; /* random return value */
}

int main()
{
    time_t now = time(NULL);
    task_t* t1 = TaskCreate(Callback, "Hello Task 1", 2, now);
    task_t* t2 = TaskCreate(Callback, "Hello Task 2", 0, now + 1);
    if (TaskIsBad(t1))
    {
        printf("Failed to create task t1\n");
        return 1;
    }

    if (TaskIsBad(t2))
    {
        printf("Failed to create task t2\n");
        TaskDestroy(t1);
        return 1;
    }

    printf("t1 UID counter=%lu next_run=%ld interval=%d\n",(unsigned long)GetTaskUID(t1).counter,(long)NextTaskRun(t1), TaskInterval(t1));
    printf("t2 UID counter=%lu next_run=%ld interval=%d\n", (unsigned long)GetTaskUID(t2).counter, (long)NextTaskRun(t2), TaskInterval(t2));

    printf("Running t1: return=%d\n", TaskRun(t1));
    printf("Running t2: return=%d\n", TaskRun(t2));

    printf("Compare t1 vs t2: %d\n", TaskCompareNextRun(t1, t2));

    BumpTaskNextRun(t1);
    printf("t1 bumped next_run=%ld\n", (long)NextTaskRun(t1));

    sleep(1);
    now = time(NULL);
    TaskRescheduleFromNow(t1, now);
    printf("t1 rescheduled next_run=%ld\n", (long)NextTaskRun(t1));

    TaskSetParam(t1, "New Param for t1");
    printf("t1 param is now: %s\n", (const char*)TaskParam(t1));

    TaskSetInterval(t1, 5);
    printf("t1 new interval=%d\n", TaskInterval(t1));

    TaskDestroy(t1);
    TaskDestroy(t2);

    printf("All task tests completed successfully.\n");
    return 0;
}
