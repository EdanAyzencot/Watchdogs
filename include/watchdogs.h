/************************************************************
* Author - Edan Ayzencot                                    *
* Date - 23/11/2025                                         *
* Reviewer - andrew hashbani                                *
*********************************************************/

#ifndef __WATCHDOGS_H__
#define __WATCHDOGS_H__

#include <signal.h>

 
 /******* Public API ***************/
 
 /*
    Called once from the application to attach it to the watchdog
    mechanism and, if needed, start or reconnect to the WD process.
 */
 int WDStart(char* argv[]);
 
 /*
    Called from the application to stop the watchdog
    process and clean up all watchdog-related resources.
 */
 int WDStop(void);
 
#endif /* __WATCHDOGS_H__ */
