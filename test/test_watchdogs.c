/************************************************************
* Author - Edan Ayzencot                                    *
* Date - 23/11/2025                                         *
* Reviewer - andrew hashbani                                  *
*********************************************************/

#include <stdio.h>
#include <unistd.h>
#include <stdlib.h> 

#include "watchdogs.h"

int main(int argc, char *argv[])
{
    int i = 0;
    char *run_as_wd_env = getenv("RUN_AS_WD");
    int is_wd = (NULL != run_as_wd_env);
    (void)argc;

    printf("[main] pid=%d, RUN_AS_WD=%s\n", (int)getpid(), is_wd ? "SET" : "NULL");
    fflush(stdout);

    if(0 != WDStart(argv))
    {
        printf("%s: WDStart failed in pid=%d\n", is_wd ? "Watchdog" : "Client", (int)getpid());
        fflush(stdout);
        return 1;
    }

    setbuf(stdout, NULL);
    if(is_wd)
    {
        printf("Watchdog: started (pid=%d), monitoring app (ppid=%d)...\n", (int)getpid(), (int)getppid());
        fflush(stdout);
        while(1)
        {
            pause();
        }
    }
    
    else
    {
        printf("Client: WD started, doing some work...\n");
        fflush(stdout);

        while(1)
        {
            printf("Client work iteration %d (pid=%d)\n", i, (int)getpid());
            fflush(stdout);

            sleep(1);
            ++i;

            if(i == 10)
            {
                printf("Client: simulating crash now!\n");
                fflush(stdout);
                *(volatile int *)0 = 42; /* deliberate segfault */
            }
        }
    }

    return 0;
}

