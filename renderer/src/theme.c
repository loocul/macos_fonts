/* SPDX-License-Identifier: MIT */
#include "theme.h"

#include <dlfcn.h>
#include <poll.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#define PORTAL_POLL_INTERVAL_NS (250000000ULL) /* 250 ms */
#define PORTAL_CALL_TIMEOUT_US  (50000ULL)     /* 50 ms */

typedef struct sd_bus sd_bus;
typedef struct sd_bus_message sd_bus_message;
typedef struct sd_bus_slot sd_bus_slot;
typedef struct sd_bus_error sd_bus_error;
typedef int (*sd_bus_msg_handler_t)(sd_bus_message *m, void *userdata, sd_bus_error *ret_error);

static struct {
    void *lib;
    int (*open_user)(sd_bus **ret);
    int (*set_timeout)(sd_bus *bus, uint64_t usec);
    int (*call_method)(sd_bus *bus, const char *dest, const char *path, const char *iface,
                       const char *member, sd_bus_error *err, sd_bus_message **reply,
                       const char *types, ...);
    int (*call_method_async)(sd_bus *bus, sd_bus_slot **slot, const char *dest, const char *path,
                             const char *iface, const char *member, sd_bus_msg_handler_t callback,
                             void *userdata, const char *types, ...);
    int (*flush)(sd_bus *bus);
    int (*msg_is_error)(sd_bus_message *m, const char *name);
    int (*read)(sd_bus_message *m, const char *types, ...);
    int (*peek_type)(sd_bus_message *m, char *ret_type, const char **ret_contents);
    int (*read_basic)(sd_bus_message *m, char type, void *ret);
    int (*enter_container)(sd_bus_message *m, char type, const char *contents);
    int (*exit_container)(sd_bus_message *m);
    sd_bus_message *(*msg_unref)(sd_bus_message *m);
    int (*match_signal)(sd_bus *bus, sd_bus_slot **ret, const char *sender, const char *path,
                        const char *iface, const char *member, sd_bus_msg_handler_t cb,
                        void *userdata);
    sd_bus_slot *(*slot_unref)(sd_bus_slot *slot);
    int (*get_fd)(sd_bus *bus);
    int (*process)(sd_bus *bus, sd_bus_message **ret);
    sd_bus *(*close_unref)(sd_bus *bus);
    sd_bus *(*flush_close_unref)(sd_bus *bus);
    bool tried;
    bool ok;
} g_sb;

static pthread_mutex_t g_theme_mu = PTHREAD_MUTEX_INITIALIZER;
static pthread_once_t g_atfork_once = PTHREAD_ONCE_INIT;

static sd_bus *g_bus = NULL;
static sd_bus_slot *g_slot = NULL;
static sd_bus_slot *g_init_slots[4] = {NULL, NULL, NULL, NULL};
static bool g_inited = false;
static _Atomic bool g_bus_failed = false;
static _Atomic bool g_shutting_down = false;
static int g_bus_pid = 0;
static bool g_debug_enabled = false;

static _Atomic int g_ready_pid = 0;
static _Atomic int g_color_scheme = 0;
static _Atomic int g_contrast = 0;
static _Atomic uint64_t g_last_poll_ns = 0;

static uint64_t monotonic_ns(void) {
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0) return 0;
    return (uint64_t)ts.tv_sec * 1000000000ULL + (uint64_t)ts.tv_nsec;
}

static void atfork_prepare(void) {
    pthread_mutex_lock(&g_theme_mu);
}

static void atfork_parent(void) {
    pthread_mutex_unlock(&g_theme_mu);
}

static void atfork_child(void) {
    /* Do not touch or close parent's D-Bus socket in the child process. */
    g_bus = NULL;
    g_slot = NULL;
    for (size_t i = 0; i < 4; i++) g_init_slots[i] = NULL;
    g_inited = false;
    atomic_store_explicit(&g_bus_failed, false, memory_order_relaxed);
    g_bus_pid = 0;
    atomic_store_explicit(&g_ready_pid, 0, memory_order_relaxed);
    atomic_store_explicit(&g_last_poll_ns, 0, memory_order_relaxed);
    pthread_mutex_unlock(&g_theme_mu);
}

static void register_atfork_once(void) {
    pthread_atfork(atfork_prepare, atfork_parent, atfork_child);
}

static bool dbus_socket_reachable(const char *dbus_addr, const char *xdg_rt) {
    char sock_path[512];
    if (dbus_addr && *dbus_addr) {
        if (strncmp(dbus_addr, "unix:path=", 10) == 0) {
            const char *p = dbus_addr + 10;
            size_t n = strcspn(p, ",;");
            if (n == 0 || n >= sizeof(sock_path)) return false;
            memcpy(sock_path, p, n);
            sock_path[n] = '\0';
            return access(sock_path, R_OK | W_OK) == 0;
        }
        return true;
    }
    if (!xdg_rt || !*xdg_rt) return false;
    int len = snprintf(sock_path, sizeof(sock_path), "%s/bus", xdg_rt);
    if (len <= 0 || (size_t)len >= sizeof(sock_path)) return false;
    return access(sock_path, R_OK | W_OK) == 0;
}

static bool load_libsystemd_locked(void) {
    if (g_sb.tried) return g_sb.ok;
    g_sb.tried = true;

    const char *dbus_addr = secure_getenv("DBUS_SESSION_BUS_ADDRESS");
    const char *xdg_rt = secure_getenv("XDG_RUNTIME_DIR");
    if (!dbus_socket_reachable(dbus_addr, xdg_rt)) {
        return false;
    }

    g_sb.lib = dlopen("libsystemd.so.0", RTLD_LAZY | RTLD_LOCAL);
    if (!g_sb.lib) return false;

    g_sb.open_user = (int (*)(sd_bus **))dlsym(g_sb.lib, "sd_bus_open_user");
    g_sb.set_timeout = (int (*)(sd_bus *, uint64_t))dlsym(g_sb.lib, "sd_bus_set_method_call_timeout");
    g_sb.call_method =
        (int (*)(sd_bus *, const char *, const char *, const char *, const char *,
                 sd_bus_error *, sd_bus_message **, const char *, ...))
            dlsym(g_sb.lib, "sd_bus_call_method");
    g_sb.call_method_async =
        (int (*)(sd_bus *, sd_bus_slot **, const char *, const char *, const char *, const char *,
                 sd_bus_msg_handler_t, void *, const char *, ...))
            dlsym(g_sb.lib, "sd_bus_call_method_async");
    g_sb.flush = (int (*)(sd_bus *))dlsym(g_sb.lib, "sd_bus_flush");
    g_sb.msg_is_error =
        (int (*)(sd_bus_message *, const char *))dlsym(g_sb.lib, "sd_bus_message_is_method_error");
    g_sb.read = (int (*)(sd_bus_message *, const char *, ...))dlsym(g_sb.lib, "sd_bus_message_read");
    g_sb.peek_type = (int (*)(sd_bus_message *, char *, const char **))
        dlsym(g_sb.lib, "sd_bus_message_peek_type");
    g_sb.read_basic =
        (int (*)(sd_bus_message *, char, void *))dlsym(g_sb.lib, "sd_bus_message_read_basic");
    g_sb.enter_container = (int (*)(sd_bus_message *, char, const char *))
        dlsym(g_sb.lib, "sd_bus_message_enter_container");
    g_sb.exit_container = (int (*)(sd_bus_message *))dlsym(g_sb.lib, "sd_bus_message_exit_container");
    g_sb.msg_unref = (sd_bus_message *(*)(sd_bus_message *))dlsym(g_sb.lib, "sd_bus_message_unref");
    g_sb.match_signal =
        (int (*)(sd_bus *, sd_bus_slot **, const char *, const char *, const char *, const char *,
                 sd_bus_msg_handler_t, void *))dlsym(g_sb.lib, "sd_bus_match_signal");
    g_sb.slot_unref = (sd_bus_slot *(*)(sd_bus_slot *))dlsym(g_sb.lib, "sd_bus_slot_unref");
    g_sb.get_fd = (int (*)(sd_bus *))dlsym(g_sb.lib, "sd_bus_get_fd");
    g_sb.process = (int (*)(sd_bus *, sd_bus_message **))dlsym(g_sb.lib, "sd_bus_process");
    g_sb.close_unref = (sd_bus *(*)(sd_bus *))dlsym(g_sb.lib, "sd_bus_close_unref");
    g_sb.flush_close_unref =
        (sd_bus *(*)(sd_bus *))dlsym(g_sb.lib, "sd_bus_flush_close_unref");

    g_sb.ok = g_sb.open_user && g_sb.set_timeout && g_sb.call_method && g_sb.read &&
              g_sb.peek_type && g_sb.read_basic && g_sb.enter_container && g_sb.exit_container &&
              g_sb.msg_unref && g_sb.match_signal && g_sb.slot_unref && g_sb.get_fd &&
              g_sb.process && (g_sb.close_unref || g_sb.flush_close_unref);
    if (!g_sb.ok) {
        dlclose(g_sb.lib);
        g_sb.lib = NULL;
    }
    return g_sb.ok;
}

static bool read_variant_u32(sd_bus_message *m, uint32_t *out, int depth) {
    if (depth > 4) return false;
    char type = 0;
    const char *contents = NULL;
    if (g_sb.peek_type(m, &type, &contents) <= 0) return false;
    if (type == 'v') {
        if (g_sb.enter_container(m, 'v', contents) <= 0) return false;
        bool ok = read_variant_u32(m, out, depth + 1);
        g_sb.exit_container(m);
        return ok;
    }
    if (type == 'u') {
        return g_sb.read_basic(m, 'u', out) > 0;
    }
    if (type == 'i') {
        int32_t v = 0;
        if (g_sb.read_basic(m, 'i', &v) > 0) {
            *out = (uint32_t)v;
            return true;
        }
    }
    return false;
}

static void apply_portal_setting(const char *key, uint32_t val) {
    if (!key) return;
    if (strcmp(key, "color-scheme") == 0) {
        int cs = (val <= 2) ? (int)val : 0;
        atomic_store_explicit(&g_color_scheme, cs, memory_order_relaxed);
        if (g_debug_enabled) {
            fprintf(stderr, "[macsmooth] portal appearance color-scheme=%d\n", cs);
        }
    } else if (strcmp(key, "contrast") == 0) {
        int ct = (val == 1) ? 1 : 0;
        atomic_store_explicit(&g_contrast, ct, memory_order_relaxed);
        if (g_debug_enabled) {
            fprintf(stderr, "[macsmooth] portal appearance contrast=%d\n", ct);
        }
    }
}

static int on_setting_changed(sd_bus_message *m, void *userdata, sd_bus_error *ret_error) {
    (void)userdata;
    (void)ret_error;
    const char *ns = NULL;
    const char *key = NULL;
    if (g_sb.read(m, "ss", &ns, &key) < 0 || !ns || !key) return 0;
    if (strcmp(ns, "org.freedesktop.appearance") != 0) return 0;
    uint32_t val = 0;
    if (g_sb.enter_container(m, 'v', NULL) > 0) {
        if (read_variant_u32(m, &val, 0)) {
            apply_portal_setting(key, val);
        }
        g_sb.exit_container(m);
    }
    return 0;
}

typedef struct {
    const char *key;
    uint8_t slot_idx;
    bool is_fallback;
} portal_query_ctx_t;

static portal_query_ctx_t k_portal_ctx[4] = {
    {"color-scheme", 0, false},
    {"contrast", 1, false},
    {"color-scheme", 2, true},
    {"contrast", 3, true},
};

static int on_initial_setting_reply(sd_bus_message *m, void *userdata, sd_bus_error *ret_error) {
    (void)ret_error;
    const portal_query_ctx_t *ctx = (const portal_query_ctx_t *)userdata;
    if (!ctx || !m) return 0;

    if (g_init_slots[ctx->slot_idx]) {
        g_sb.slot_unref(g_init_slots[ctx->slot_idx]);
        g_init_slots[ctx->slot_idx] = NULL;
    }

    bool err = g_sb.msg_is_error && g_sb.msg_is_error(m, NULL);
    uint32_t val = 0;
    if (!err && read_variant_u32(m, &val, 0)) {
        apply_portal_setting(ctx->key, val);
        return 0;
    }

    if (!ctx->is_fallback && g_bus && g_sb.call_method_async) {
        size_t fb_idx = (size_t)ctx->slot_idx + 2u;
        g_sb.call_method_async(g_bus, &g_init_slots[fb_idx],
                               "org.freedesktop.portal.Desktop",
                               "/org/freedesktop/portal/desktop",
                               "org.freedesktop.portal.Settings", "Read",
                               on_initial_setting_reply, &k_portal_ctx[fb_idx],
                               "ss", "org.freedesktop.appearance", ctx->key);
        if (g_sb.flush) g_sb.flush(g_bus);
    }
    return 0;
}

static bool query_portal_u32(sd_bus *bus, const char *key, uint32_t *out) {
    static const char *k_members[2] = {"ReadOne", "Read"};
    for (int i = 0; i < 2; i++) {
        sd_bus_message *reply = NULL;
        int r = g_sb.call_method(bus, "org.freedesktop.portal.Desktop",
                                 "/org/freedesktop/portal/desktop",
                                 "org.freedesktop.portal.Settings", k_members[i], NULL, &reply,
                                 "ss", "org.freedesktop.appearance", key);
        if (r >= 0 && reply) {
            bool ok = read_variant_u32(reply, out, 0);
            g_sb.msg_unref(reply);
            if (ok) return true;
        } else if (reply) {
            g_sb.msg_unref(reply);
        }
    }
    return false;
}

static void close_bus_locked(void) {
    if (g_sb.ok) {
        for (size_t i = 0; i < 4; i++) {
            if (g_init_slots[i]) {
                g_sb.slot_unref(g_init_slots[i]);
                g_init_slots[i] = NULL;
            }
        }
        if (g_slot) {
            g_sb.slot_unref(g_slot);
            g_slot = NULL;
        }
        if (g_bus) {
            if (g_sb.close_unref) {
                g_sb.close_unref(g_bus);
            } else if (g_sb.flush_close_unref) {
                g_sb.flush_close_unref(g_bus);
            }
            g_bus = NULL;
        }
    }
}

static void drain_bus_locked(void);

static void init_bus_locked(int pid, const macsmooth_config_t *cfg) {
    g_inited = true;
    g_bus_pid = pid;
    g_debug_enabled = cfg->debug;

    if (!load_libsystemd_locked()) {
        atomic_store_explicit(&g_bus_failed, true, memory_order_release);
        return;
    }

    sd_bus *bus = NULL;
    if (g_sb.open_user(&bus) < 0 || !bus) {
        atomic_store_explicit(&g_bus_failed, true, memory_order_release);
        return;
    }

    g_sb.set_timeout(bus, PORTAL_CALL_TIMEOUT_US);
    g_bus = bus;

    sd_bus_slot *slot = NULL;
    if (g_sb.match_signal(bus, &slot, "org.freedesktop.portal.Desktop",
                          "/org/freedesktop/portal/desktop", "org.freedesktop.portal.Settings",
                          "SettingChanged", on_setting_changed, NULL) >= 0) {
        g_slot = slot;
    }

    if (g_sb.call_method_async) {
        if (cfg->theme_override < 0) {
            g_sb.call_method_async(bus, &g_init_slots[0],
                                   "org.freedesktop.portal.Desktop",
                                   "/org/freedesktop/portal/desktop",
                                   "org.freedesktop.portal.Settings", "ReadOne",
                                   on_initial_setting_reply, &k_portal_ctx[0],
                                   "ss", "org.freedesktop.appearance", "color-scheme");
        }
        if (cfg->contrast_override < 0) {
            g_sb.call_method_async(bus, &g_init_slots[1],
                                   "org.freedesktop.portal.Desktop",
                                   "/org/freedesktop/portal/desktop",
                                   "org.freedesktop.portal.Settings", "ReadOne",
                                   on_initial_setting_reply, &k_portal_ctx[1],
                                   "ss", "org.freedesktop.appearance", "contrast");
        }
        if (g_sb.flush) g_sb.flush(bus);
        drain_bus_locked();
    } else {
        uint32_t v = 0;
        if (cfg->theme_override < 0 && query_portal_u32(bus, "color-scheme", &v)) {
            apply_portal_setting("color-scheme", v);
        }
        if (cfg->contrast_override < 0 && query_portal_u32(bus, "contrast", &v)) {
            apply_portal_setting("contrast", v);
        }
    }
}

static void drain_bus_locked(void) {
    if (!g_bus || !g_sb.ok) return;
    int fd = g_sb.get_fd(g_bus);
    if (fd < 0) {
        close_bus_locked();
        atomic_store_explicit(&g_bus_failed, true, memory_order_release);
        return;
    }

    struct pollfd pfd;
    pfd.fd = fd;
    pfd.events = POLLIN;
    pfd.revents = 0;
    if (poll(&pfd, 1, 0) <= 0) return;
    if (pfd.revents & (POLLERR | POLLHUP | POLLNVAL)) {
        close_bus_locked();
        atomic_store_explicit(&g_bus_failed, true, memory_order_release);
        return;
    }
    if (!(pfd.revents & POLLIN)) return;

    for (int i = 0; i < 32; i++) {
        int r = g_sb.process(g_bus, NULL);
        if (r < 0) {
            close_bus_locked();
            atomic_store_explicit(&g_bus_failed, true, memory_order_release);
            break;
        }
        if (r == 0) break;
    }
}

__attribute__((destructor)) static void theme_cleanup_dtor(void) {
    atomic_store_explicit(&g_shutting_down, true, memory_order_release);
    if (pthread_mutex_trylock(&g_theme_mu) == 0) {
        int pid = (int)getpid();
        if (g_bus_pid == pid && g_sb.ok && g_sb.close_unref) {
            for (size_t i = 0; i < 4; i++) {
                if (g_init_slots[i]) {
                    g_sb.slot_unref(g_init_slots[i]);
                    g_init_slots[i] = NULL;
                }
            }
            if (g_slot) {
                g_sb.slot_unref(g_slot);
                g_slot = NULL;
            }
            if (g_bus) {
                g_sb.close_unref(g_bus);
                g_bus = NULL;
            }
        }
        g_inited = false;
        atomic_store_explicit(&g_ready_pid, 0, memory_order_relaxed);
        pthread_mutex_unlock(&g_theme_mu);
    }
}

macsmooth_theme_state_t macsmooth_theme_get(const macsmooth_config_t *cfg) {
    macsmooth_theme_state_t st = {0, 0};
    if (!cfg) return st;

    if (!cfg->theme_sync || (cfg->theme_override >= 0 && cfg->contrast_override >= 0)) {
        st.color_scheme = (cfg->theme_override >= 0) ? cfg->theme_override : 0;
        st.contrast = (cfg->contrast_override >= 0) ? cfg->contrast_override : 0;
        return st;
    }

    if (atomic_load_explicit(&g_shutting_down, memory_order_acquire)) {
        st.color_scheme = (cfg->theme_override >= 0)
                              ? cfg->theme_override
                              : atomic_load_explicit(&g_color_scheme, memory_order_relaxed);
        st.contrast = (cfg->contrast_override >= 0)
                          ? cfg->contrast_override
                          : atomic_load_explicit(&g_contrast, memory_order_relaxed);
        return st;
    }

    int pid = (int)getpid();
    uint64_t now = monotonic_ns();
    int ready_pid = atomic_load_explicit(&g_ready_pid, memory_order_acquire);

    if (ready_pid == pid) {
        uint64_t last = atomic_load_explicit(&g_last_poll_ns, memory_order_relaxed);
        bool bus_failed = atomic_load_explicit(&g_bus_failed, memory_order_acquire);
        if (bus_failed || now <= last || now - last < PORTAL_POLL_INTERVAL_NS) {
            st.color_scheme = (cfg->theme_override >= 0)
                                  ? cfg->theme_override
                                  : atomic_load_explicit(&g_color_scheme, memory_order_relaxed);
            st.contrast = (cfg->contrast_override >= 0)
                              ? cfg->contrast_override
                              : atomic_load_explicit(&g_contrast, memory_order_relaxed);
            return st;
        }
        if (pthread_mutex_trylock(&g_theme_mu) == 0) {
            if (g_inited && g_bus_pid == pid &&
                !atomic_load_explicit(&g_bus_failed, memory_order_relaxed)) {
                atomic_store_explicit(&g_last_poll_ns, now, memory_order_relaxed);
                drain_bus_locked();
            }
            pthread_mutex_unlock(&g_theme_mu);
        }
    } else {
        pthread_once(&g_atfork_once, register_atfork_once);
        pthread_mutex_lock(&g_theme_mu);
        if ((!g_inited || g_bus_pid != pid) &&
            !atomic_load_explicit(&g_shutting_down, memory_order_acquire)) {
            init_bus_locked(pid, cfg);
            atomic_store_explicit(&g_last_poll_ns, now, memory_order_relaxed);
            atomic_store_explicit(&g_ready_pid, pid, memory_order_release);
        }
        pthread_mutex_unlock(&g_theme_mu);
    }

    st.color_scheme = (cfg->theme_override >= 0)
                          ? cfg->theme_override
                          : atomic_load_explicit(&g_color_scheme, memory_order_relaxed);
    st.contrast = (cfg->contrast_override >= 0)
                      ? cfg->contrast_override
                      : atomic_load_explicit(&g_contrast, memory_order_relaxed);
    return st;
}

int macsmooth_theme_effective_level(const macsmooth_config_t *cfg, macsmooth_theme_state_t st) {
    if (!cfg) return 0;
    if (st.color_scheme == 1) {
        if (cfg->dark_level_explicit || !cfg->level_explicit) {
            return cfg->dark_level;
        }
    }
    return cfg->level;
}

double macsmooth_theme_effective_grade(const macsmooth_config_t *cfg, macsmooth_theme_state_t st) {
    if (!cfg) return 0.0;
    double g = cfg->grade;
    if (st.color_scheme == 1) g += cfg->dark_grade;
    if (st.contrast == 1) g += cfg->high_contrast_grade;
    if (g > 1.0) g = 1.0;
    if (g < -1.0) g = -1.0;
    return g;
}
