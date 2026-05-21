/************************************************************
* Author - Edan Ayzencot                                    *
* Date - 17/08/2025                                         *
* Reviewer - liad amor                                      *
*************************************************************/

#ifndef __UID_H__
#define __UID_H__

#include <ifaddrs.h> /*ifaddr, getifaddr()*/
#include <stddef.h> /* size_t */
#include <time.h> /* time_t, time() */
#include <unistd.h> /* pid_t, getpid() */

#define UID_IP_LENGTH 16 /* "255.255.255.255" + '\0' */

typedef struct uid
{
    size_t counter;
    pid_t pid; 
    time_t time_stamp; 
    char ip_addr[UID_IP_LENGTH]; /* full dotted IP string + null terminator */
} uuid_t;

/*
    GetUID returns a new UID to the user.
    @return- a new valid UID
    @error - if IP allocation failed, returns a bad UID.
    @time complexity - O(1), space complexity - O(1). */
    
uuid_t GetUID();

/*
   IsSameUID checks if 2 UIDs are the same UIDs.
    @params - uid1 and uid2 are both UIDs to check.
    @return - 1 if same, 0 if not.
    time coplexity - O(1), space complexity - O(1). */
    
int IsSameUID(uuid_t uid1, uuid_t uid2);
/*
    GetBadUID returns a bad UID.
    @return - a bad UID.
    time complexity - O(1), space complexity - O(1). */
    
uuid_t GetBadUID();


#endif /* __UID_H__ */
