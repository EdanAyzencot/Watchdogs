/************************************************************
* Author - Edan Ayzencot                                    *
* Date - 23/11/2025                                         *
* Reviewer - andrew hashbani                                  *
*********************************************************/

#include <stddef.h> /* size_t */
#include <stdlib.h> /* exit, getenv, setenv, unsetenv, malloc, free */
#include <string.h> /* memset */
#include <unistd.h> /* execvp, getpid, getppid, sleep */
#include <signal.h> /* sigaction, sigemptyset, sig_atomic_t */
#include <semaphore.h> /* sem_t, sem_open, sem_wait, sem_post, sem_close, sem_unlink */
#include <sys/types.h> /* pid_t */
#include <fcntl.h> /* O_CREAT */
#include <pthread.h> /* pthread_t, pthread_create, pthread_join */
#include <errno.h> /* errno, EINTR */

#include "watchdogs.h" /* header declarations */
#include "schedular.h" /* scheduler functions api */
#include "uid.h" /* GetBadUid */

#define STOP_RETRY_COUNT (3) /* max attempts to stop before send SIGKILL */
#define STOP_RETRY_SLEEP (1) /* check if did send sigusr2 every X seconds */
#define MAX_MISSED_PINGS (3) /* X ticks max without response before restart */
#define PING_INTERVAL_SEC (1) /* every X seconds send ping */
#define WD_SEM_NAME "/watchdogs_sem" /* name of semaphore */
#define WD_EXEC_PATH "./bin/test_watchdogs" /* binary name of watchdogs file */

/************************ description ***********************************/

/*
    This module implements a software watchdog mechanism
    between an application process (APP) and watchdog process (WD).

    High level behavior:
    1. The APP calls WDStart(argv)
    2. Periodic monitoring
    3. Stopping the watchdog (WDStop)
    4. Synchronization and signals
    5. Global state and lifetime

    The module relies only on scheduler API, POSIX signals, threads,
    processes, and a named semaphore without changing the public header.    
*/

/*********************** structs *********************************/

typedef struct WatchDog
{
    pid_t self_pid; /* my pid */
    pid_t partner_pid; /* my partner's pid */
    int is_watchdog; /* 0 if process, 1 if watchdog */
    int has_sched_thread; /* 1 if created succesfully, 0 if not */
    scheduler_t* sched; /* current scheduler */
    sem_t* sem_sync; /* sync WDStart between app to WD */
    volatile sig_atomic_t self_counter; /* every tick of the task, add 1 */
    volatile sig_atomic_t wd_signaled_stop; /* in app, got signal from WD */
    volatile sig_atomic_t app_signaled_stop; /* in WD, got signal from APP */ 
    char** app_argv; /* for restarting the app */
    pthread_t thread_sched; /* the thread that runs the scheduler */
} watchdogs_t;

volatile sig_atomic_t g_wd_pid; /* global */
static watchdogs_t g_watchdogs; /* global */

/********************** static declarations *********************/

/* semaphore helpers */
static int SemaphoreInit();
static int SignalPartnerReady();
static int SignalSelfReady();

/* signal logic helpers */
static void WDSignalHandler(int sig);
static int DefineSignals();

/* scheduler wrapper */
static void* SchedulerThreadWrapper(void *arg);

/* sending pings + checking task */
static int TaskPingAndCheck(void* param);

/* watchdog restart application */
static int RestartApp(watchdogs_t* wd);

/* WDStart helpers */
static void InitApp();
static int StartWDProcess(char* argv[], pid_t* pid);
static int FirstConnection();
static int StartAppThreadScheduler();
static int WDStartAfterRestart(char* argv[]);

/* env helpers */
static void SetWDPidEnv(pid_t pid);

/* constructor/destructor */
static void WDLibraryCtor(void) __attribute__((constructor));
static void WDLibraryDtor(void) __attribute__((destructor));

/************************ implementation **************************/

int WDStart(char *argv[])
{
    int status = 0;
    pid_t wd_pid = 0;
    char *run_as_wd = getenv("RUN_AS_WD");
    char *restart_wd = getenv("RESTART_WD");

    if(NULL != run_as_wd)
    {
        unsetenv("RUN_AS_WD");
        return WDStartAfterRestart(argv);
    }

    if(NULL != restart_wd)
    {
        unsetenv("RESTART_WD");
        InitApp();

        g_watchdogs.is_watchdog = 0;
        g_watchdogs.self_pid = getpid();
        g_watchdogs.partner_pid = getppid();
        g_wd_pid = g_watchdogs.partner_pid;
        g_watchdogs.app_argv = argv;

        SetWDPidEnv(g_watchdogs.partner_pid);
        status = FirstConnection();
        if(0 != status)
        {
            return -1;
        }

        status = StartAppThreadScheduler();
        if(0 != status)
        {
            return -1;
        }

        return 0;
    }
    
    InitApp();
    status = StartWDProcess(argv, &wd_pid);
    if(0 != status)
    {
        return -1;
    }
    
    g_watchdogs.partner_pid = wd_pid;
    g_wd_pid = wd_pid;
    SetWDPidEnv(g_watchdogs.partner_pid);
    status = FirstConnection();
    
    if(0 != status)
    {
        return -1;
    }
    
    status = StartAppThreadScheduler();
    if(0 != status)
    {
        return -1;
    }
    
    return 0;
}

int WDStop()
{
    int status = 0;
    size_t attempts = 0;
    
    if(0 >= g_watchdogs.partner_pid)
    {
        return -1;
    }
    
    g_watchdogs.wd_signaled_stop = 0;
    for(attempts = 0; attempts < STOP_RETRY_COUNT && !g_watchdogs.wd_signaled_stop; ++attempts)
    {
        status = kill(g_watchdogs.partner_pid, SIGUSR2);
        if(0 != status)
        {
            break;
        }
        
        sleep(STOP_RETRY_SLEEP);
    }
    
    if(!g_watchdogs.wd_signaled_stop)
    {
        kill(g_watchdogs.partner_pid, SIGKILL);
    }
    
    if(NULL != g_watchdogs.sched)
    {
        SchedulerStop(g_watchdogs.sched);
        if(g_watchdogs.has_sched_thread)
        {
            pthread_join(g_watchdogs.thread_sched, NULL);
            g_watchdogs.has_sched_thread = 0;
        }
        
        SchedulerDestroy(g_watchdogs.sched);
        g_watchdogs.sched = NULL;
    }
    
    if(NULL != g_watchdogs.sem_sync)
    {
        sem_close(g_watchdogs.sem_sync);
        g_watchdogs.sem_sync = NULL;
    }
    
    g_wd_pid = 0;
    unsetenv("UNDER_WD");
    unsetenv("WD_PID");
    return 0;
}

/************************* helpers ********************************/

static int SemaphoreInit()
{
    g_watchdogs.sem_sync = sem_open(WD_SEM_NAME, O_CREAT, 0666, 0);
    if(SEM_FAILED == g_watchdogs.sem_sync)
    {
        g_watchdogs.sem_sync = NULL;
        return -1;
    }
    
    return 0;
}

static int SignalPartnerReady()
{
    int status = 0;
    status = sem_wait(g_watchdogs.sem_sync);
    return status;
}

static int SignalSelfReady()
{
    int status = sem_post(g_watchdogs.sem_sync);
    return status;  
}

static void WDSignalHandler(int sig)
{
    switch(sig)
    {
        case SIGUSR1:
            g_watchdogs.self_counter = 0;
            break;
                
        case SIGUSR2: 
            if(g_watchdogs.is_watchdog)
            {
                g_watchdogs.app_signaled_stop = 1;   
                if(NULL != g_watchdogs.sched)
                {
                    SchedulerStop(g_watchdogs.sched);
                }
            }
            
            else
            {
                g_watchdogs.wd_signaled_stop = 1;
            }
            
            break;
          
        default:
            break;
    }
}

static int DefineSignals()
{
    struct sigaction sa;
    int status = 0;
    
    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = WDSignalHandler;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = 0;
    
    status = sigaction(SIGUSR1, &sa, NULL);
    if(0 != status)
    {
        return -1;
    }
    
    status = sigaction(SIGUSR2, &sa, NULL);
    if(0 != status)
    {
        return -1;
    }
    
    return 0;
}

static void* SchedulerThreadWrapper(void *arg)
{
    scheduler_t* sched = (scheduler_t*)arg;
    SchedulerRun(sched);
    return NULL;
}

static int TaskPingAndCheck(void* param)
{
    watchdogs_t* wd = (watchdogs_t*)param;
    
    if(0 < wd->partner_pid)
    {
        kill(wd->partner_pid, SIGUSR1);
    }
    
    ++wd->self_counter; 
    if(MAX_MISSED_PINGS <= wd->self_counter)
    {
        if(wd->is_watchdog)
        {
            kill(wd->partner_pid, SIGKILL);
            RestartApp(wd);
        }
    
        wd->self_counter = 0;
    }
    
    return 0;
}

static int RestartApp(watchdogs_t* wd)
{ 
    pid_t child_pid = 0;
    
    if(NULL == wd->app_argv || NULL == wd->app_argv[0])
    {
        return -1;
    }
    
    child_pid = fork();
    if(0 > child_pid)
    {
        return -1;
    }
    
    if(0 == child_pid)
    {
       setenv("RESTART_WD", "1", 1);
       execvp(wd->app_argv[0], wd->app_argv);
       _exit(1);
    }
    
    wd->partner_pid = child_pid;
    wd->self_counter = 0;
    
    return 0;
}

static void InitApp()
{
    memset(&g_watchdogs, 0, sizeof(g_watchdogs));
    g_watchdogs.is_watchdog = 0;
    g_watchdogs.self_pid = getpid();
    g_watchdogs.has_sched_thread = 0;
    g_watchdogs.sem_sync = NULL;
    g_watchdogs.self_counter = 0;
}

static int StartWDProcess(char* argv[], pid_t* pid)
{
    size_t argc = 0;
    size_t i = 0;
    char** wd_argv = NULL;
    pid_t wd_pid = 0;
    
    while(NULL != argv[argc])
    {
        ++argc;
    }
    
    g_watchdogs.app_argv = argv;
    wd_argv = (char**)malloc((argc + 2) * sizeof(char*));
    if(NULL == wd_argv)
    {
        return -1;
    }
    
    wd_argv[0] = WD_EXEC_PATH;
    for(i = 0; i < argc; ++i)
    {
        wd_argv[i + 1] = argv[i];
    }
    
    wd_argv[argc + 1] = NULL;    
    wd_pid = fork();
    if (0 > wd_pid)
    { 
        free(wd_argv);
        return -1;
    }
    
    if(0 == wd_pid)
    {
        SetWDPidEnv(getpid());
        setenv("RUN_AS_WD", "1", 1);
        execvp(WD_EXEC_PATH, wd_argv);
        _exit(1);
    }
    
    free(wd_argv);
    *pid = wd_pid;
    
    return 0;
}

static int FirstConnection()
{
    int status = 0;
    
    status = SemaphoreInit();
    if(0 != status)
    {
        return -1;
    }
    
    status = DefineSignals();
    if(0 != status)
    {
        return -1;
    }

    if(g_watchdogs.is_watchdog)
    {
        status = SignalPartnerReady();   
        if (0 != status)
        {
            return -1;
        }
    }
    
    else
    {
        status = SignalSelfReady();  
        if(0 != status)
        {
            return -1;
        }
    }

    setenv("UNDER_WD", "1", 1);
    
    return 0;
}

static int StartAppThreadScheduler()
{
    int status = 0;
    uuid_t task_uid = {0};
    uuid_t bad_uid = {0};
    
    g_watchdogs.sched = SchedulerCreate();
    if(NULL == g_watchdogs.sched)
    {
        return -1;
    }
    
    task_uid = SchedulerTaskAdd(g_watchdogs.sched, PING_INTERVAL_SEC, PING_INTERVAL_SEC, TaskPingAndCheck, &g_watchdogs);
    bad_uid = GetBadUID();
    if(IsSameUID(task_uid, bad_uid))
    {
        SchedulerDestroy(g_watchdogs.sched);
        g_watchdogs.sched = NULL;
        return -1;
    }
    
    status = pthread_create(&g_watchdogs.thread_sched, NULL, SchedulerThreadWrapper, g_watchdogs.sched);
    if(0 != status)
    {
        SchedulerDestroy(g_watchdogs.sched);
        g_watchdogs.sched = NULL;
        return -1;
    }
    
    g_watchdogs.has_sched_thread = 1;
    
    return 0;  
}

static int WDStartAfterRestart(char* argv[])
{
    int status = 0;
    
    InitApp();
    g_watchdogs.is_watchdog = 1;
    g_watchdogs.self_pid = getpid();
    g_watchdogs.partner_pid = getppid();
    g_wd_pid = g_watchdogs.partner_pid;
    
    if(NULL != argv && NULL != argv[1])
    {
        g_watchdogs.app_argv = &argv[1];
    }
    
    else
    {
        g_watchdogs.app_argv = NULL;
    }
    
    status = FirstConnection();
    if(0 != status)
    {
        return -1;
    }
    
    status = StartAppThreadScheduler();
    if(0 != status)
    {
        return -1;
    }
    
    return 0;
}

static void SetWDPidEnv(pid_t pid)
{
    char buf[32] = {0};
    char *p = buf + sizeof(buf);
    long v = pid;
    int neg = 0;

    *--p = '\0';
    if(0 == v)
    {
        *--p = '0';
    }
    
    else
    {
        if(v < 0)
        {
            neg = 1;
            v = -v;
        }

        while(v > 0 && p > buf)
        {
            *--p = (char)('0' + (v % 10));
            v /= 10;
        }

        if(neg && p > buf)
        {
            *--p = '-';
        }
    }

    setenv("WD_PID", p, 1);
}

static void WDLibraryCtor(void)
{
    memset(&g_watchdogs, 0, sizeof(g_watchdogs));
}

static void WDLibraryDtor(void)
{
    if(NULL != g_watchdogs.sched)
    {
        SchedulerStop(g_watchdogs.sched);
        if(g_watchdogs.has_sched_thread)
        {
            pthread_join(g_watchdogs.thread_sched, NULL);
            g_watchdogs.has_sched_thread = 0;
        }

        SchedulerDestroy(g_watchdogs.sched);
        g_watchdogs.sched = NULL;
    }

    if(NULL != g_watchdogs.sem_sync)
    {
        sem_close(g_watchdogs.sem_sync);
        if(g_watchdogs.is_watchdog)
        {
            sem_unlink(WD_SEM_NAME);
        }
        g_watchdogs.sem_sync = NULL;
    }

    unsetenv("UNDER_WD");
    unsetenv("WD_PID");
}

