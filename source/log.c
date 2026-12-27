/* Tiny diagnostic log for PS3: TTY + /dev_hdd0/tmp/pscloud.log.
 * The file can be fetched with webMAN FTP or the web file manager. */
#include <stdio.h>
#include <stdarg.h>
#include <string.h>

#include "log.h"

static FILE *g_log;

void plog_init(void)
{
    g_log = fopen("/dev_hdd0/tmp/pscloud.log", "w");
    if (g_log) {
        fprintf(g_log, "PS Cloud diagnostic log\n");
        fflush(g_log);
    }
}

void plog_close(void)
{
    if (g_log) {
        fclose(g_log);
        g_log = NULL;
    }
}

void plog(const char *fmt, ...)
{
    char buf[512];
    va_list ap;

    va_start(ap, fmt);
    vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);

    printf("[pscloud] %s\n", buf);
    if (g_log) {
        fprintf(g_log, "%s\n", buf);
        fflush(g_log);
    }
}
