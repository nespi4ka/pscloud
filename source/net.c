/* PS Cloud - PS3 network backend.
 *
 *  - monitors the PS3 link with netCtl
 *  - resolves and probes both services over TCP/443 in detached threads
 *  - talks to the local webMAN MOD HTTP server to open the PS3 browser
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

#include <ppu-types.h>
#include <sys/systime.h>
#include <sys/thread.h>
#include <net/net.h>
#include <net/netctl.h>
#include <netinet/in.h>
#include <arpa/inet.h>

#include "app.h"
#include "log.h"

#define THREAD_STACK 0x20000
#define PROBE_TIMEOUT_MS 5000
#define WEBMAN_PORTS 2
#define JOB_RING 8

static const char *const k_hosts[SVC_COUNT] = {
    "cloud.vkplay.ru",
    "igromir.yandex.ru"
};

typedef struct {
    int idx;
    int attempt;
    int seq;
} NetJob;

static NetJob g_jobs[SVC_COUNT][JOB_RING];
static int g_job_slot[SVC_COUNT];
static NetJob g_webman_jobs[JOB_RING];

static int g_net_inited;
static int g_netctl_inited;
static int g_last_net_state = -1;
static volatile int g_webman_seq;
static volatile int g_active_workers;
static uint64_t g_last_auto_ms;

uint64_t app_now_ms(void)
{
    u64 sec = 0, nsec = 0;
    sysGetCurrentTime(&sec, &nsec);
    return sec * 1000ull + nsec / 1000000ull;
}

/* ------------------------------------------------------------------ */
/* Non-blocking connect + poll (works with PSL1GHT's netPoll)         */
/* ------------------------------------------------------------------ */

static int net_connect_poll(int s, const struct sockaddr_in *sa, int timeout_ms)
{
    int one = 1;
    int r;
    struct pollfd pfd;

    netSetSockOpt(s, SOL_SOCKET, SO_NBIO, &one, sizeof(one));
    r = netConnect(s, (const struct sockaddr *)sa, sizeof(*sa));
    if (r == 0) return 1;

    memset(&pfd, 0, sizeof(pfd));
    pfd.fd = s;
    pfd.events = POLLOUT;
    r = netPoll(&pfd, 1, timeout_ms);
    if (r > 0 && (pfd.revents & POLLOUT) &&
        !(pfd.revents & (POLLERR | POLLHUP | POLLNVAL))) {
        return 1;
    }
    return 0;
}

static void make_sockaddr(struct sockaddr_in *sa, u32 addr_be, int port)
{
    memset(sa, 0, sizeof(*sa));
    sa->sin_len = sizeof(*sa);
    sa->sin_family = AF_INET;
    sa->sin_port = htons((unsigned short)port);
    sa->sin_addr.s_addr = addr_be;
}

/* ------------------------------------------------------------------ */
/* Service probes                                                     */
/* ------------------------------------------------------------------ */

static void probe_worker(void *arg)
{
    NetJob *job = (NetJob *)arg;
    int idx = job->idx;
    int attempt = job->attempt;
    ServiceProbe *pr = &g_app.probe[idx];
    struct net_hostent *he = NULL;
    u32 addr = 0;
    int s = -1;
    int ok = 0;
    struct sockaddr_in sa;
    struct in_addr ia;

    he = netGetHostByName(k_hosts[idx]);
    if (!he || he->h_addrtype != AF_INET || he->h_length != 4 || !he->h_addr_list) {
        if (pr->attempt == attempt) pr->state = PROBE_FAIL_DNS;
        goto done;
    }
    {
        u32 *list = (u32 *)(uintptr_t)he->h_addr_list;
        if (!list[0]) {
            if (pr->attempt == attempt) pr->state = PROBE_FAIL_DNS;
            goto done;
        }
        addr = list[0];
    }
    ia.s_addr = addr;
    if (pr->attempt == attempt) {
        snprintf(pr->ip, sizeof(pr->ip), "%s", inet_ntoa(ia));
        pr->state = PROBE_TCP;
        plog("probe[%d] dns ok: %s", idx, pr->ip);
    }

    s = netSocket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (s < 0) {
        if (pr->attempt == attempt) pr->state = PROBE_FAIL_TCP;
        goto done;
    }
    make_sockaddr(&sa, addr, 443);
    ok = net_connect_poll(s, &sa, PROBE_TIMEOUT_MS);
    netClose(s);
    if (pr->attempt == attempt) {
        pr->state = ok ? PROBE_OK : PROBE_FAIL_TCP;
        plog("probe[%d] tcp 443 %s", idx, ok ? "ok" : "failed");
    }

done:
    g_active_workers--;
    sysThreadExit(0);
}

static void start_probe(int idx)
{
    ServiceProbe *pr = &g_app.probe[idx];
    int attempt = ++pr->attempt;
    NetJob *job;
    sys_ppu_thread_t tid;
    char name[32];

    pr->ip[0] = '\0';
    pr->state = PROBE_DNS;
    pr->started_ms = (int)(unsigned int)app_now_ms();

    job = &g_jobs[idx][g_job_slot[idx] % JOB_RING];
    g_job_slot[idx]++;
    job->idx = idx;
    job->attempt = attempt;

    snprintf(name, sizeof(name), "pscloud-probe%d", idx);
    g_active_workers++;
    if (sysThreadCreate(&tid, probe_worker, job, 700, THREAD_STACK, 0, name) != 0) {
        g_active_workers--;
        pr->state = PROBE_FAIL_DNS;
    }
}

void app_net_request_probes(void)
{
    if (g_app.net_state != NET_ONLINE) return;
    for (int i = 0; i < SVC_COUNT; i++) start_probe(i);
}

/* ------------------------------------------------------------------ */
/* webMAN MOD bridge                                                  */
/* ------------------------------------------------------------------ */

static const unsigned short k_webman_ports[WEBMAN_PORTS] = { 80, 8080 };
static u32 g_webman_addr;       /* address where webMAN answered (loopback or own IP) */
static u64 g_last_poll_ms;

static u32 own_ip_addr(void)
{
    struct in_addr ia;
    memset(&ia, 0, sizeof(ia));
    if (g_app.ip[0] && inet_pton(AF_INET, g_app.ip, &ia) == 1) return ia.s_addr;
    return 0;
}

static int webman_send_request(u32 addr, int port, const char *request, int wait_reply,
                               char *reply, size_t reply_size)
{
    int s = -1;
    int ok = 0;
    struct sockaddr_in sa;
    int sent;
    struct pollfd pfd;
    int r;

    if (g_app.net_state != NET_ONLINE) return 0;

    s = netSocket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (s < 0) return 0;

    make_sockaddr(&sa, addr, port);
    if (!net_connect_poll(s, &sa, 600)) {
        netClose(s);
        return 0;
    }

    /* Wait briefly until the socket is writable (it is non-blocking). */
    memset(&pfd, 0, sizeof(pfd));
    pfd.fd = s;
    pfd.events = POLLOUT;
    r = netPoll(&pfd, 1, 300);
    if (r <= 0 || !(pfd.revents & POLLOUT)) {
        netClose(s);
        return 0;
    }

    sent = (int)netSend(s, request, strlen(request), 0);
    if (sent <= 0) {
        netClose(s);
        return 0;
    }

    if (wait_reply && reply && reply_size > 1) {
        reply[0] = '\0';
        memset(&pfd, 0, sizeof(pfd));
        pfd.fd = s;
        pfd.events = POLLIN;
        r = netPoll(&pfd, 1, 700);
        if (r > 0 && (pfd.revents & POLLIN)) {
            int n = (int)netRecv(s, reply, reply_size - 1, 0);
            if (n > 0) {
                reply[n] = '\0';
                ok = 1;
            }
        }
    } else {
        ok = 1;
    }

    netClose(s);
    return ok;
}

static void webman_worker(void *arg)
{
    NetJob *job = (NetJob *)arg;
    int seq = job->seq;
    int found_port = 0;
    u32 found_addr = 0;
    char reply[128];
    u32 addrs[2];
    int naddrs = 0;
    static const char req[] =
        "GET / HTTP/1.0\r\n"
        "Host: 127.0.0.1\r\n"
        "User-Agent: PSCloud/" APP_VERSION "\r\n"
        "Connection: close\r\n\r\n";

    /* Loopback first; some PS3 network setups only reach the local server
     * through the console's LAN address, so try that as well. */
    addrs[naddrs++] = htonl(0x7F000001u);
    {
        u32 own = own_ip_addr();
        if (own && own != addrs[0]) addrs[naddrs++] = own;
    }

    for (int a = 0; a < naddrs && !found_port; a++) {
        for (int i = 0; i < WEBMAN_PORTS; i++) {
            unsigned short port = k_webman_ports[i];
            if (g_app.net_state != NET_ONLINE) break;
            if (webman_send_request(addrs[a], port, req, 1, reply, sizeof(reply))) {
                if (strncmp(reply, "HTTP/", 5) == 0) {
                    found_port = port;
                    found_addr = addrs[a];
                    break;
                }
            }
        }
    }

    if (g_webman_seq == seq) {
        if (found_port) {
            g_webman_addr = found_addr;
            g_app.webman_port = found_port;
            g_app.webman_state = WEBMAN_READY;
            plog("webMAN ready on %s:%d", found_addr == htonl(0x7F000001u) ? "127.0.0.1" : g_app.ip, found_port);
        } else {
            g_webman_addr = 0;
            g_app.webman_port = 80;
            g_app.webman_state = WEBMAN_MISSING;
            plog("webMAN not found on ports 80/8080 (loopback and %s)", g_app.ip[0] ? g_app.ip : "own IP");
        }
    }
    g_active_workers--;
    sysThreadExit(0);
}

void app_net_request_webman(void)
{
    int seq = ++g_webman_seq;
    NetJob *job;
    sys_ppu_thread_t tid;

    g_app.webman_state = WEBMAN_CHECKING;
    job = &g_webman_jobs[seq % JOB_RING];
    job->seq = seq;
    job->idx = 0;
    job->attempt = seq;

    g_active_workers++;
    if (sysThreadCreate(&tid, webman_worker, job, 700, THREAD_STACK, 0, "pscloud-webman") != 0) {
        g_active_workers--;
        g_app.webman_state = WEBMAN_MISSING;
    }
}

/* Send GET /browser.ps3?<url> to the local webMAN server.  On success webMAN
 * wakes up the PS3 browser with that URL (and normally closes this app). */
int app_net_webman_open(const char *url)
{
    char req[768];
    int port = g_app.webman_port ? g_app.webman_port : 80;
    u32 own = own_ip_addr();
    u32 tries[2];
    int ntries = 0;
    int ok;

    snprintf(req, sizeof(req),
             "GET /browser.ps3?%s HTTP/1.0\r\n"
             "Host: 127.0.0.1\r\n"
             "User-Agent: PSCloud/" APP_VERSION "\r\n"
             "Connection: close\r\n\r\n",
             url);
    tries[ntries++] = g_webman_addr ? g_webman_addr : htonl(0x7F000001u);
    if (own && own != tries[0]) tries[ntries++] = own;

    for (int i = 0; i < ntries; i++) {
        plog("webman open via %s:%d: %s",
             tries[i] == htonl(0x7F000001u) ? "127.0.0.1" : g_app.ip, port, url);
        ok = webman_send_request(tries[i], port, req, 0, NULL, 0);
        if (ok) return 1;
    }
    return 0;
}

/* ------------------------------------------------------------------ */
/* Link monitoring                                                    */
/* ------------------------------------------------------------------ */

void app_net_init(void)
{
    s32 ret;
    memset(g_jobs, 0, sizeof(g_jobs));
    memset(g_webman_jobs, 0, sizeof(g_webman_jobs));
    memset(g_job_slot, 0, sizeof(g_job_slot));
    g_webman_seq = 0;
    g_webman_addr = 0;
    g_last_net_state = -1;
    g_last_auto_ms = 0;
    g_last_poll_ms = 0;

    ret = netInitialize();
    plog("netInitialize -> 0x%08x", (unsigned)ret);
    if (ret < 0) {
        g_app.net_state = NET_OFFLINE;
        return;
    }
    g_net_inited = 1;
    if (netCtlInit() == 0) {
        g_netctl_inited = 1;
    } else {
        plog("netCtlInit failed");
    }
    g_app.net_state = NET_UNKNOWN;
    g_app.webman_state = WEBMAN_UNKNOWN;
}

static void update_net_info(void)
{
    union net_ctl_info info;
    memset(&info, 0, sizeof(info));
    if (netCtlGetInfo(NET_CTL_INFO_DEVICE, &info) == 0) {
        if (info.device == NET_CTL_DEVICE_WIRELESS) snprintf(g_app.iface, sizeof(g_app.iface), "Wi-Fi");
        else snprintf(g_app.iface, sizeof(g_app.iface), "Ethernet");
    } else {
        snprintf(g_app.iface, sizeof(g_app.iface), "PS3");
    }
    memset(&info, 0, sizeof(info));
    if (netCtlGetInfo(NET_CTL_INFO_IP_ADDRESS, &info) == 0) {
        snprintf(g_app.ip, sizeof(g_app.ip), "%.15s", info.ip_address);
    } else {
        g_app.ip[0] = '\0';
    }
}

void app_net_poll(void)
{
    s32 st = NET_CTL_STATE_Disconnected;
    int state;
    uint64_t now = app_now_ms();

    /* Poll the link every 500 ms instead of every frame: netCtl is a syscall
     * and the main loop polls pad input much more often. */
    if (g_last_poll_ms && now - g_last_poll_ms < 500ull) return;
    g_last_poll_ms = now;

    if (!g_netctl_inited || netCtlGetState(&st) != 0) {
        /* Without netCtl we cannot tell the link state; keep whatever we had. */
        if (g_app.net_state == NET_UNKNOWN) g_app.net_state = NET_OFFLINE;
        return;
    }

    if (st == NET_CTL_STATE_IPObtained) state = NET_ONLINE;
    else if (st == NET_CTL_STATE_Disconnected) state = NET_OFFLINE;
    else state = NET_CONNECTING;

    if (state != g_last_net_state) {
        g_last_net_state = state;
        g_app.net_state = state;
        plog("link state -> %d (iface=%s ip=%s)", state, g_app.iface, g_app.ip);

        if (state == NET_ONLINE) {
            update_net_info();
            plog("network online: iface=%s ip=%s", g_app.iface, g_app.ip);
            g_last_auto_ms = now;
            app_net_request_probes();
            app_net_request_webman();
        } else {
            g_app.iface[0] = '\0';
            g_app.ip[0] = '\0';
            if (state == NET_OFFLINE) {
                g_app.webman_state = WEBMAN_MISSING;
                for (int i = 0; i < SVC_COUNT; i++) {
                    g_app.probe[i].attempt++;
                    g_app.probe[i].state = PROBE_IDLE;
                }
            }
        }
    } else if (state == NET_ONLINE && now - g_last_auto_ms > 60000ull) {
        g_last_auto_ms = now;
        app_net_request_probes();
        app_net_request_webman();
    }
}

void app_net_shutdown(void)
{
    /* Let short-lived probe workers finish before tearing libnet down. */
    for (int i = 0; i < 150 && g_active_workers > 0; i++) usleep(10000);
    if (g_active_workers == 0) {
        if (g_netctl_inited) {
            netCtlTerm();
            g_netctl_inited = 0;
        }
        if (g_net_inited) {
            netDeinitialize();
            g_net_inited = 0;
        }
    }
}
