/************************************************************
* Author - Edan Ayzencot                                    *
* Date - 17/08/2025                                         *
* Reviewer - liad amor                                      *
*************************************************************/

#include <stdio.h> /* printf */
#include <string.h> /* strncmp */
#include <time.h> /* time_t */

#include "uid.h" /* header declarations */

int main()
{
    uuid_t uid1 = {0};
    uuid_t uid2 = {0};
    uuid_t bad_uid = {0};
    
    printf("=== UID TEST START ===\n");
    
    uid1 = GetUID();
    printf("UID1-> counter: %ld, pid = %d, time = %ld, ip = %s\n", 
            uid1.counter, uid1.pid, (long)uid1.time_stamp, uid1.ip_addr);
    
    uid2 = GetUID();
    printf("UID2-> counter: %ld, pid = %d, time = %ld, ip = %s\n", 
            uid2.counter, uid2.pid, (long)uid2.time_stamp, uid2.ip_addr);
            
    if (uid2.counter == uid1.counter + 1)
    {
        printf("Counter incremented correctly.\n");
    }
    else
    {
        printf("Counter did not increment correctly.\n");
    }
    
    if (IsSameUID(uid1, uid1))
    {
        printf("UID1 is same as itself.\n");
    }
    else
    {
        printf("UID1 not equal to itself.\n");
    }

    if (!IsSameUID(uid1, uid2))
    {
        printf("UID1 and UID2 are different.\n");
    }
    else
    {
        printf("UID1 and UID2 reported as same.\n");
    }
    
    bad_uid = GetBadUID();
    printf("Bad UID -> counter: %ld, pid: %d, time: %ld, ip: %s\n",
           bad_uid.counter, bad_uid.pid, (long)bad_uid.time_stamp, bad_uid.ip_addr);
    
    if (bad_uid.counter == 0 && bad_uid.pid == (pid_t)-1 && bad_uid.time_stamp == (time_t)-1 &&
        0 == strncmp(uid1.ip_addr, uid2.ip_addr, sizeof(uid1.ip_addr)))
    {
        printf("Bad UID fields set correctly.\n");
    }
    else
    {
        printf("Bad UID fields incorrect.\n");
    }

    printf("=== UID TEST END ===\n");
    return 0;
    
}
