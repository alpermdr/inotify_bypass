#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <fcntl.h>
#include <signal.h>

#define SYSCTL_PATH    "/proc/sys/fs/inotify/max_user_instances"
#define START_VALUE    "0\n"
#define RESTORE_VALUE  "1024\n"

/* async-signal-safe: uses only open/write/close */
static int write_sysctl(const char *value)
{
    int fd = open(SYSCTL_PATH, O_WRONLY);
    if (fd < 0)
        return -1;

    size_t  len = strlen(value);
    ssize_t n   = write(fd, value, len);
    int     saved = errno;
    close(fd);

    errno = saved;
    return (n == (ssize_t)len) ? 0 : -1;
}

/* Runs on normal exit (return / exit()) */
static void restore_on_exit(void)
{
    if (write_sysctl(RESTORE_VALUE) == 0)
        fprintf(stderr, "[restore] %s = 1024\n", SYSCTL_PATH);
    else
        fprintf(stderr, "[restore] error: %s\n", strerror(errno));
}

/* Runs when terminated by a signal */
static void signal_handler(int sig)
{
    /* Only async-signal-safe calls are allowed here */
    write_sysctl(RESTORE_VALUE);
    _exit(128 + sig);
}

int main(void)
{
    if (geteuid() != 0) {
        fprintf(stderr, "This program must be run as root.\n");
        return 1;
    }

    /* Install signal handlers */
    struct sigaction sa;
    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = signal_handler;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = 0;

    sigaction(SIGINT,  &sa, NULL);   /* Ctrl+C   */
    sigaction(SIGTERM, &sa, NULL);   /* kill     */
    sigaction(SIGHUP,  &sa, NULL);   /* terminal */

    /* Restore sysctl on normal exit */
    atexit(restore_on_exit);

    /* Set the value to 0 */
    if (write_sysctl(START_VALUE) != 0) {
        fprintf(stderr, "write error: %s\n", strerror(errno));
        return 1;
    }

    printf("Set       : %s = 0\n", SYSCTL_PATH);
    printf("On exit   : %s will be restored to 1024\n", SYSCTL_PATH);
    printf("Press Ctrl+C to stop\n");

    /* ---- Your actual work goes here ---- */
    while (1)
        pause();   /* wait for a signal */

    return 0;      /* atexit runs if reached */
}
