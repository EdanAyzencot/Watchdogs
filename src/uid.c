/************************************************************
* Author - Edan Ayzencot                                    *
* Date - 17/08/2025                                         *
* Reviewer - liad amor                                      *
*************************************************************/

/*==============================================================================
  uid.c — process-scoped unique ID for the scheduler (C89)
  ------------------------------------------------------------------------------
    Provide a "uuid_t" used as a stable handle for tasks
    and erase/match operations in the scheduler.

  uuid_t:
    - counter    : process-local monotonic counter (increments per GetUID()).
    - pid        : process ID from getpid().
    - time_stamp : wall-clock seconds from time(NULL).
    - ip_addr    : first non-loopback IPv4 of the host as dotted-quad string
                   (falls back to "0.0.0.0" if none is found).

  How it is achieved:
    - pid distinguishes processes on the same host.
    - time_stamp separates different time windows.
    - counter prevents collisions within the same second in the same process.
    - ip_addr distinguishes hosts (or stays "0.0.0.0" as a safe fallback).
    This is all for scheduler task identity & ordering.

==============================================================================*/

#include <unistd.h>         /* getpid */
#include <time.h>           /* time, time_t */
#include <ifaddrs.h>        /* getifaddrs, freeifaddrs */
#include <sys/types.h>      /* socket types */
#include <sys/socket.h>     /* sockaddr, AF_INET */
#include <netinet/in.h>     /* sockaddr_in, ntohl */
#include <arpa/inet.h>      /* inet_ntop */
#include <string.h>         /* strncpy, strncmp */
#include <stdlib.h>         /* NULL */
#include <pthread.h>        /* pthread_mutex_t, pthread_mutex_lock */

#include "uid.h"

#define UID_IP_INITIALIZE "0.0.0.0" /* initialization of ip_addr */
#define UID_IP_LENGTH 16 /* "255.255.255.255" + '\0' */

static size_t uid_counter = 0; /* a global counter increment */ 
static pthread_mutex_t uid_counter_mutex = PTHREAD_MUTEX_INITIALIZER;

/*============================ Declarations ==================================*/

static int GetFirstIp(char* ip_out, size_t size_out);

/*============================== Helper =====================================*/

static int GetFirstIp(char* ip_out, size_t size_out)
{ 
    struct ifaddrs* head = NULL;
    struct ifaddrs* iter = NULL;
    int iter_found = 0;
    
    /* ensure clear output buffer */
    
    if(0 < size_out)
    {
        ip_out[0] = '\0';
    }
    
    /* get linked list of network interfaces and check if error occured */ 
    
    if(0 != getifaddrs(&head))
    {
        return 0;
    }
    
    iter = head;
    
    while(NULL != iter && 0 == iter_found)
    {
        if(iter->ifa_addr && AF_INET == iter->ifa_addr->sa_family) /* checks the ip is v4 type */
        {
            struct sockaddr_in* sa = (struct sockaddr_in*)iter->ifa_addr; /* cast for ipv4 fields */
            if (0x7F000001UL != ntohl(sa->sin_addr.s_addr)) /* skips loopback at 127.0.0.1 */ 
            {
                if (0 < size_out && NULL != inet_ntop(AF_INET, &sa->sin_addr, ip_out, size_out)) /* converting binary ip to string ip */
                {
                    iter_found = 1;
                }
            }
        } 
        iter = iter->ifa_next;
    }
    freeifaddrs(head); /* free linked list */
    return iter_found;
}

uuid_t GetUID()
{
   char ip_buff[UID_IP_LENGTH] = {0};
   uuid_t uid = {0};  
   
   /* get a machine IP, if error fallback to "0.0.0.0" */
   
   if(!GetFirstIp(ip_buff, sizeof(ip_buff)))
   {
      strncpy(ip_buff, UID_IP_INITIALIZE, sizeof(ip_buff) - 1);
      ip_buff[sizeof(ip_buff) - 1] = '\0';
   }
   
   pthread_mutex_lock(&uid_counter_mutex);
   ++uid_counter;
   uid.counter = uid_counter;
   pthread_mutex_unlock(&uid_counter_mutex);

   uid.pid = getpid();
   uid.time_stamp = time(NULL);
   
   /* copy ip string, forcing termination */
   
   strncpy(uid.ip_addr, ip_buff, sizeof(uid.ip_addr) - 1);
   uid.ip_addr[sizeof(uid.ip_addr) - 1] = '\0';
   return uid;     
}

int IsSameUID(uuid_t uid1, uuid_t uid2)
{
    return (uid1.counter == uid2.counter) && (uid1.pid == uid2.pid) && 
    (uid1.time_stamp == uid2.time_stamp) && (0 == strncmp(uid1.ip_addr, uid2.ip_addr, sizeof(uid1.ip_addr)));
}

uuid_t GetBadUID()
{
    uuid_t bad_uid = {0};
    bad_uid.counter = 0;
    bad_uid.time_stamp = (time_t)-1; /* sentinel value */
    bad_uid.pid = (pid_t)-1;
    
    strncpy(bad_uid.ip_addr, UID_IP_INITIALIZE, sizeof(bad_uid.ip_addr) - 1); /* leave space for null terminator */
    bad_uid.ip_addr[sizeof(bad_uid.ip_addr) - 1] = '\0';
    return bad_uid;  
}

