/************************************************************
* Author - Edan Ayzencot                                    *
* Date - 17/08/2025                                         *
* Reviewer - liad amor                                      *
*************************************************************/

#include <stdio.h>  /* printf */
#include "schedular.h" /* header declarartions */
#include "uid.h" /* uses: uuid_t, GetBadUID */

#define CHECK(desc, expr) printf("%-30s : %s\n", desc, (expr) ? "PASS" : "FAIL")

/* ===== Callbacks ===== */

typedef struct
{
    scheduler_t *sched;
    int *count;
    int stop_after;
} ctx_t;

static int CbInc(void *p)
{
    ctx_t *c = (ctx_t *)p;

    if (c && c->count)
    {
        ++(*c->count);
    }

    if (c && c->sched && c->stop_after > 0 && *c->count >= c->stop_after)
    {
        SchedulerStop(c->sched);
    }

    return 0;
}

static int CbFail(void *p)
{
    (void)p;
    return 77; /* non-zero failure */
}

/* ===== Tests ===== */

static void TestCreateEmpty(void)
{
    scheduler_t *s = NULL;

    s = SchedulerCreate();

    CHECK("Create not NULL", s != NULL);
    CHECK("Empty at start", SchedulerIsEmpty(s) == 1);
    CHECK("Size 0 at start", SchedulerSize(s) == 0);

    SchedulerDestroy(s);
}

static void TestStopBeforeRun(void)
{
    scheduler_t *s = NULL;
    int rc = 0;

    s = SchedulerCreate();
    SchedulerStop(s);
    rc = SchedulerRun(s);

    CHECK("Run returns 0 on stop", rc == 0);
    CHECK("Still empty", SchedulerIsEmpty(s) == 1);

    SchedulerDestroy(s);
}

static void TestClampNegativeDelay(void)
{
    scheduler_t *s = NULL;
    int n = 0;
    ctx_t c; /* initialize fields explicitly below */

    s = SchedulerCreate();

    c.sched = NULL;
    c.count = &n;
    c.stop_after = 0;

    SchedulerTaskAdd(s, -5, 0, CbInc, &c); /* should clamp to 0 */
    SchedulerRun(s);

    CHECK("Counter incremented", n == 1);
    CHECK("Queue empty after run", SchedulerIsEmpty(s) == 1);

    SchedulerDestroy(s);
}

static void TestEqualTimeTasks(void)
{
    scheduler_t *s = NULL;
    int a = 0;
    int b = 0;
    ctx_t ca = {0};
    ctx_t cb = {0};

    s = SchedulerCreate();

    ca.sched = NULL; 
    ca.count = &a; 
    ca.stop_after = 0;
    cb.sched = NULL; 
    cb.count = &b; 
    cb.stop_after = 0;

    SchedulerTaskAdd(s, 1, 0, CbInc, &ca);
    SchedulerTaskAdd(s, 1, 0, CbInc, &cb);

    SchedulerRun(s);

    CHECK("Task A ran", a == 1);
    CHECK("Task B ran", b == 1);
    CHECK("Queue empty after run", SchedulerIsEmpty(s) == 1);

    SchedulerDestroy(s);
}

static void TestPeriodicStop(void)
{
    scheduler_t *s = NULL;
    int n = 0;
    ctx_t c = {0};

    s = SchedulerCreate();

    c.sched = s;
    c.count = &n;
    c.stop_after = 3; /* stop after 3 runs */

    SchedulerTaskAdd(s, 0, 1, CbInc, &c);
    SchedulerRun(s);

    CHECK("Ran 3 times", n == 3);
    CHECK("Queue not empty (periodic)", SchedulerIsEmpty(s) == 0);

    SchedulerDestroy(s);
}

static void TestRemoveUID(void)
{
    scheduler_t *s = NULL;
    int x = 0;
    int y = 0;
    ctx_t cx = {0};
    ctx_t cy = {0};
    uuid_t uid = GetBadUID();

    s = SchedulerCreate();

    cx.sched = NULL; 
    cx.count = &x;
    cx.stop_after = 0;
    cy.sched = NULL; 
    cy.count = &y; 
    cy.stop_after = 0;

    uid = SchedulerTaskAdd(s, 0, 0, CbInc, &cx);
    SchedulerTaskAdd(s, 0, 0, CbInc, &cy);

    SchedulerTaskRemove(s, uid);
    SchedulerRun(s);

    CHECK("Removed task did not run", x == 0);
    CHECK("Other task ran", y == 1);
    CHECK("Queue empty after run", SchedulerIsEmpty(s) == 1);

    SchedulerDestroy(s);
}

static void TestClearTasks(void)
{
    scheduler_t *s = NULL;
    int x = 0;
    ctx_t cx = {0};

    s = SchedulerCreate();

    cx.sched = NULL; cx.count = &x; cx.stop_after = 0;

    SchedulerTaskAdd(s, 2, 0, CbInc, &cx);
    SchedulerClear(s);
    SchedulerRun(s);

    CHECK("Task was cleared", x == 0);
    CHECK("Queue empty", SchedulerIsEmpty(s) == 1);

    SchedulerDestroy(s);
}

static void TestFailStopsAndDrains(void)
{
    scheduler_t *s = NULL;
    int rc = 0;

    s = SchedulerCreate();
    SchedulerTaskAdd(s, 0, 0, CbFail, NULL);
    rc = SchedulerRun(s);

    CHECK("Run returned fail code", rc == 77);
    CHECK("Queue drained after fail", SchedulerIsEmpty(s) == 1);

    SchedulerDestroy(s);
}

/* ===== Main ===== */

int main(void)
{
    printf("== Scheduler Tests ==\n\n");

    TestCreateEmpty();
    TestStopBeforeRun();
    TestClampNegativeDelay();
    TestEqualTimeTasks();
    TestPeriodicStop();
    TestRemoveUID();
    TestClearTasks();
    TestFailStopsAndDrains();

    printf("\n== All Done ==\n");

    return 0;
}

