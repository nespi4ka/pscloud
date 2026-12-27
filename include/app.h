#ifndef PSCLOUD_APP_H
#define PSCLOUD_APP_H

#include <stdint.h>
#include <stddef.h>

typedef struct _cairo cairo_t;

#define APP_NAME       "PS Cloud"
#define APP_VERSION    "1.0.5"
#define APP_BUILD_DATE "2026-12-27"

#define UI_W 1280
#define UI_H 720

typedef enum {
    SVC_VK = 0,
    SVC_YANDEX = 1,
    SVC_COUNT = 2
} ServiceId;

typedef enum {
    SCREEN_HOME = 0,
    SCREEN_DETAIL = 1
} ScreenId;

typedef enum {
    OVERLAY_NONE = 0,
    OVERLAY_HELP = 1,
    OVERLAY_EXIT = 2,
    OVERLAY_LAUNCH_ERR = 3,
    OVERLAY_LAUNCH_OK = 4
} OverlayId;

typedef enum {
    LAUNCH_IDLE = 0,
    LAUNCH_SENDING = 1,
    LAUNCH_SUCCESS = 2,
    LAUNCH_FAILED = 3,
    LAUNCH_NO_WEBMAN = 4
} LaunchState;

typedef enum {
    NET_UNKNOWN = 0,
    NET_OFFLINE = 1,
    NET_CONNECTING = 2,
    NET_ONLINE = 3
} NetState;

typedef enum {
    WEBMAN_UNKNOWN = 0,
    WEBMAN_CHECKING = 1,
    WEBMAN_READY = 2,
    WEBMAN_MISSING = 3
} WebmanState;

typedef enum {
    PROBE_IDLE = 0,
    PROBE_DNS = 1,
    PROBE_TCP = 2,
    PROBE_OK = 3,
    PROBE_FAIL_DNS = 4,
    PROBE_FAIL_TCP = 5
} ProbeState;

typedef struct {
    const char *name;
    const char *name_short;
    const char *domain;
    const char *url;
    const char *tagline;
    const char *description;
    const char *requirements[3];
    const char *note;
    double accent_r, accent_g, accent_b;
    double accent2_r, accent2_g, accent2_b;
    const char *const *qr;
    int qr_size;
} ServiceDef;

extern const ServiceDef g_services[SVC_COUNT];

typedef struct {
    volatile int state;      /* ProbeState */
    volatile int attempt;
    volatile int started_ms;
    char ip[32];
} ServiceProbe;

typedef struct {
    /* network + platform */
    volatile int net_state;      /* NetState */
    volatile int webman_state;   /* WebmanState */
    volatile int webman_port;
    volatile int webman_checking_seq;
    char ip[32];
    char iface[32];
    ServiceProbe probe[SVC_COUNT];

    /* launch */
    volatile int launch_state;   /* LaunchState */
    volatile int launch_started_ms;
    int launch_service;

    /* ui state */
    int screen;
    int selected;
    int overlay;
    int detail_service;
    int sel_anim[2];             /* 0..1000 */
    int fade;                    /* 0..1000 */
    int fade_dir;                /* +1 in, -1 out, 0 idle */
    int pending_screen;          /* screen to switch to after fade-out */
    int pending_overlay;
    int btn_flash_ms;
    int probe_all_seq;
    volatile int exit_requested;
    int help_from_detail;
    int tick_ms;
} AppState;

extern AppState g_app;

/* Logical pad bits (mapped from PSL1GHT ioPad in main.c). */
#define PAD_UP     0x0001u
#define PAD_DOWN   0x0002u
#define PAD_LEFT   0x0004u
#define PAD_RIGHT  0x0008u
#define PAD_CROSS  0x0010u
#define PAD_CIRCLE 0x0020u
#define PAD_TRI   0x0040u
#define PAD_SQUARE 0x0080u
#define PAD_START  0x0100u
#define PAD_SELECT 0x0200u

/* platform time in milliseconds (monotonic is fine) */
uint64_t app_now_ms(void);

/* network backend (PS3: source/net.c, preview: source/preview_net.c) */
void app_net_init(void);
void app_net_poll(void);
void app_net_shutdown(void);
void app_net_request_probes(void);
void app_net_request_webman(void);
int  app_net_webman_open(const char *url);

/* ui */
void ui_init(void);
void ui_shutdown(void);
void ui_tick(uint64_t now_ms);
void ui_draw(cairo_t *cr, int w, int h, uint64_t now_ms);
void ui_input(unsigned int pressed, int stick_x, int stick_y);
int  ui_should_redraw(void);

#endif
