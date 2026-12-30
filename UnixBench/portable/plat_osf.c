/*******************************************************************************
 *  UnixBench portable harness - Tru64 UNIX platform layer
 *
 *  For Digital UNIX / Tru64 UNIX 4.0 and 5.x on Alpha, with the system's own
 *  DEC C (or gcc).  Uses gettimeofday(), alarm(), uname(), getsysinfo() and
 *  the implver and amask instructions.
 ******************************************************************************/

#ifndef _OSF_SOURCE
#define _OSF_SOURCE
#endif

#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/time.h>
#include <sys/utsname.h>
#include <sys/sysinfo.h>
#include <machine/hal_sysinfo.h>
#ifndef __GNUC__
#include <c_asm.h>
#endif
#include "plat.h"

/* amask feature bits, and implver's values */
#define UB_AMASK_BWX    0x001
#define UB_AMASK_FIX    0x002
#define UB_AMASK_MVI    0x100
#define UB_IMPLVER_EV4  0
#define UB_IMPLVER_EV5  1
#define UB_IMPLVER_EV6  2

/* -DUB_TARGET_<cpu> records what the kernels were compiled for (cc -arch). */
#if defined(UB_TARGET_ev4)
#define UB_TARGET_NAME  "Alpha EV4 (21064)"
#define UB_TARGET_IMPL  UB_IMPLVER_EV4
#define UB_TARGET_AMASK 0
#elif defined(UB_TARGET_ev5)
#define UB_TARGET_NAME  "Alpha EV5 (21164)"
#define UB_TARGET_IMPL  UB_IMPLVER_EV5
#define UB_TARGET_AMASK 0
#elif defined(UB_TARGET_ev56)
#define UB_TARGET_NAME  "Alpha EV56 (21164A, BWX)"
#define UB_TARGET_IMPL  UB_IMPLVER_EV5
#define UB_TARGET_AMASK UB_AMASK_BWX
#elif defined(UB_TARGET_ev6)
#define UB_TARGET_NAME  "Alpha EV6 (21264)"
#define UB_TARGET_IMPL  UB_IMPLVER_EV6
#define UB_TARGET_AMASK (UB_AMASK_BWX | UB_AMASK_FIX | UB_AMASK_MVI)
#else
#define UB_TARGET_NAME  "generic"
#define UB_TARGET_IMPL  UB_IMPLVER_EV4
#define UB_TARGET_AMASK 0
#endif

#if defined(__GNUC__)
#define UB_COMPILER     ", gcc " __VERSION__
#else
#define UB_COMPILER     ", DEC C"
#endif

static volatile int *plat_alarm_flag;

void plat_init(int *argc, char ***argv)
{
    (void)argc;
    (void)argv;
}

double plat_seconds(void)
{
    struct timeval tv;

    gettimeofday(&tv, NULL);
    return (double)tv.tv_sec + (double)tv.tv_usec * 1.0e-6;
}

static void plat_on_alarm(int sig)
{
    (void)sig;
    *plat_alarm_flag = 1;
}

void plat_alarm_start(int seconds, volatile int *flag)
{
    plat_alarm_flag = flag;
    signal(SIGALRM, plat_on_alarm);
    alarm((unsigned)seconds);
}

void plat_alarm_end(void)
{
    alarm(0);
    signal(SIGALRM, SIG_DFL);
}

/* The processor family: EV4 (0), EV5 (1), EV6 (2), EV7 (3). */
static long plat_implver(void)
{
#ifdef __GNUC__
    long v;

    __asm__("implver %0" : "=r" (v));
    return v;
#else
    return asm("implver %v0");
#endif
}

/* Which of the wanted feature bits the CPU has.  amask clears the bits it
   implements; an EV4 or EV5 clears none. */
static long plat_features(long want)
{
#ifdef __GNUC__
    long v;

    __asm__("amask %1,%0" : "=r" (v) : "rI" (want));
    return want & ~v;
#else
    return want & ~asm("amask %a0, %v0", want);
#endif
}

int plat_check_target(char *buf, int len)
{
    char tmp[160];
    int ok = 1;

    sprintf(tmp, "%s%.60s", UB_TARGET_NAME, UB_COMPILER);
    if (plat_implver() < UB_TARGET_IMPL
        || plat_features(UB_TARGET_AMASK) != UB_TARGET_AMASK) {
        strcat(tmp, " - this CPU is older");
        ok = 0;
    }
    strncpy(buf, tmp, len - 1);
    buf[len - 1] = '\0';
    return ok;
}

void plat_sysinfo(char *buf, int len)
{
    static const char *const family[4] = {
        "Alpha EV4 family", "Alpha EV5 family", "Alpha EV6 family",
        "Alpha EV7 family"
    };
    struct utsname u;
    struct cpu_info ci;
    char platform[80];
    int start, mem = 0, ncpu = 1;
    long impl = plat_implver();
    char tmp[sizeof(u.sysname) + sizeof(u.release) + sizeof(platform) + 160];

    if (uname(&u) < 0) {
        strncpy(buf, "unknown Tru64 UNIX system", len - 1);
        buf[len - 1] = '\0';
        return;
    }
    sprintf(tmp, "%s %s", u.sysname, u.release);

    memset(platform, 0, sizeof(platform));
    start = 0;
    if (getsysinfo(GSI_PLATFORM_NAME, platform, sizeof(platform) - 1,
                   &start, 0) > 0)
        sprintf(tmp + strlen(tmp), "; %s", platform);
    if (impl >= 0 && impl < 4)
        sprintf(tmp + strlen(tmp), "; %s", family[impl]);

    memset(&ci, 0, sizeof(ci));
    start = 0;
    if (getsysinfo(GSI_CPU_INFO, (caddr_t)&ci, sizeof(ci), &start, 0) > 0) {
        if (ci.mhz > 0)
            sprintf(tmp + strlen(tmp), "; %d MHz", (int)ci.mhz);
        if (ci.cpus_in_box > 0)
            ncpu = (int)ci.cpus_in_box;
    }
    start = 0;
    if (getsysinfo(GSI_PHYSMEM, (caddr_t)&mem, sizeof(mem), &start, 0) > 0
        && mem > 0)
        sprintf(tmp + strlen(tmp), "; %d MB RAM", mem / 1024);
    sprintf(tmp + strlen(tmp), "; %d CPU%s", ncpu, ncpu == 1 ? "" : "s");
    strncpy(buf, tmp, len - 1);
    buf[len - 1] = '\0';
}
