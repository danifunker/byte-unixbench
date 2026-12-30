/*******************************************************************************
 *  UnixBench portable harness - AIX platform layer
 *
 *  Written for AIX 4.3 and 5.1 on 32-bit POWER and PowerPC (gcc or IBM C).
 *  Uses gettimeofday(), alarm(), uname() and _system_configuration.
 *  A binary built on 4.3 runs on 5.1; one built on 5.1 does not run on 4.3.
 ******************************************************************************/

#ifndef _ALL_SOURCE
#define _ALL_SOURCE
#endif

#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/time.h>
#include <sys/utsname.h>
#include <sys/systemcfg.h>
#include "plat.h"

/* Values of _system_configuration.architecture and .implementation.  They
   are spelled out because 4.3's header lacks the later processors. */
#define UB_ARCH_POWER   0x0001
#define UB_ARCH_PPC     0x0002

/* -DUB_TARGET_<cpu> records the instruction set of the kernels.  "com" is
   the subset POWER and PowerPC share. */
#if defined(UB_TARGET_ppc)
#define UB_TARGET_NAME  "PowerPC, scheduled for the 604"
#define UB_NEED_PPC     1
#elif defined(UB_TARGET_com)
#define UB_TARGET_NAME  "generic (POWER and PowerPC common subset)"
#define UB_NEED_PPC     0
#else
#define UB_TARGET_NAME  "POWER/PowerPC"
#define UB_NEED_PPC     0
#endif

#if defined(__GNUC__)
#define UB_COMPILER     ", gcc " __VERSION__
#else
#define UB_COMPILER     ", IBM C"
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

static const char *plat_cpu_name(unsigned long impl)
{
    switch (impl) {
    case 0x0001: return "POWER (RS1)";
    case 0x0002: return "POWER (RSC)";
    case 0x0004: return "POWER2 (RS2)";
    case 0x0008: return "PowerPC 601";
    case 0x0010: return "PowerPC 604";
    case 0x0020: return "PowerPC 603";
    case 0x0040: return "PowerPC 620";
    case 0x0080: return "POWER3 (630)";
    case 0x0100: return "RS64 (A35)";
    case 0x0200: return "RS64-II";
    case 0x0400: return "RS64-III";
    case 0x0800: return "POWER4";
    }
    return NULL;
}

int plat_check_target(char *buf, int len)
{
    char tmp[200];
    int ok = 1;

    sprintf(tmp, "%s%.60s", UB_TARGET_NAME, UB_COMPILER);
    if (UB_NEED_PPC && _system_configuration.architecture == UB_ARCH_POWER) {
        strcat(tmp, " - this CPU is POWER, not PowerPC");
        ok = 0;
    }
    strncpy(buf, tmp, len - 1);
    buf[len - 1] = '\0';
    return ok;
}

void plat_sysinfo(char *buf, int len)
{
    struct utsname u;
    unsigned long impl = (unsigned long)_system_configuration.implementation;
    int ncpu = (int)_system_configuration.ncpus;
    const char *name = plat_cpu_name(impl);
    char tmp[sizeof(u.sysname) + sizeof(u.version) + sizeof(u.release)
             + sizeof(u.machine) + 128];

    if (uname(&u) < 0) {
        strncpy(buf, "unknown AIX system", len - 1);
        buf[len - 1] = '\0';
        return;
    }
    if (ncpu < 1)
        ncpu = 1;

    /* uname's version is the major number and release the minor one.  Its
       machine field is the serial number of the box, so it is left out. */
    sprintf(tmp, "%s %s.%s", u.sysname, u.version, u.release);
    if (name != NULL)
        sprintf(tmp + strlen(tmp), "; %s", name);
    else
        sprintf(tmp + strlen(tmp), "; CPU implementation 0x%lx", impl);
    sprintf(tmp + strlen(tmp), "; L1 %d+%d KB",
            (int)_system_configuration.icache_size / 1024,
            (int)_system_configuration.dcache_size / 1024);
    if (_system_configuration.L2_cache_size > 0)
        sprintf(tmp + strlen(tmp), ", L2 %d KB",
                (int)_system_configuration.L2_cache_size / 1024);
    sprintf(tmp + strlen(tmp), "; %d CPU%s", ncpu, ncpu == 1 ? "" : "s");
    strncpy(buf, tmp, len - 1);
    buf[len - 1] = '\0';
}
