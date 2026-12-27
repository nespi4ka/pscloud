#ifndef PSCLOUD_LOG_H
#define PSCLOUD_LOG_H

void plog_init(void);
void plog_close(void);
void plog(const char *fmt, ...);

#endif
