#ifdef PSCLOUD_PREVIEW
/* PC preview backend: no real sockets, deterministic state. */
#include <time.h>
#include "app.h"

uint64_t app_now_ms(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000ull + (uint64_t)(ts.tv_nsec / 1000000);
}

void app_net_init(void) {}
void app_net_poll(void) {}
void app_net_shutdown(void) {}
void app_net_request_probes(void) {}
void app_net_request_webman(void) {}

int app_net_webman_open(const char *url)
{
    (void)url;
    return g_app.webman_state == WEBMAN_READY;
}
#endif /* PSCLOUD_PREVIEW */
