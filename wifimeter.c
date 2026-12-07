/*
 * WiFiMeter - Real-Time Wi-Fi Signal & MIMO Analyzer for Modem & Antenna Placement
 * Pure C11 — Cross-Platform (Linux nl80211, Windows Native Wi-Fi API, macOS CoreWLAN).
 *
 * Build:
 *   Linux:   gcc -O2 -Wall -Wextra -std=c11 -o wifimeter wifimeter.c -lm
 *   Windows: gcc -O2 -Wall -Wextra -std=c11 -o wifimeter.exe wifimeter.c -lwlanapi -liphlpapi -lws2_32 -lm
 *   macOS:   clang -O2 -Wall -Wextra -o wifimeter wifimeter.c platform_macos.m -framework CoreWLAN -framework Foundation -lm
 */

#ifdef _MSC_VER
#define _CRT_SECURE_NO_WARNINGS
#endif

#if defined(__linux__) && !defined(_GNU_SOURCE)
#define _GNU_SOURCE
#endif

#include <ctype.h>
#include <errno.h>
#include <math.h>
#include <signal.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#ifdef _WIN32
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0600
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <wlanapi.h>
#include <iphlpapi.h>
#include <conio.h>
#include <io.h>
#ifndef ENABLE_VIRTUAL_TERMINAL_PROCESSING
#define ENABLE_VIRTUAL_TERMINAL_PROCESSING 0x0004
#endif
#ifdef _MSC_VER
#pragma comment(lib, "wlanapi.lib")
#pragma comment(lib, "iphlpapi.lib")
#pragma comment(lib, "ws2_32.lib")
#endif
#else
#include <arpa/inet.h>
#include <dirent.h>
#include <fcntl.h>
#include <ifaddrs.h>
#include <net/if.h>
#include <netinet/in.h>
#include <sys/ioctl.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <termios.h>
#include <unistd.h>
#ifdef __linux__
#include <linux/genetlink.h>
#include <linux/netlink.h>
#include <linux/nl80211.h>
#endif
#endif

#include "wifimeter_types.h"

/* ============================================================================
 * Costanti e configurazione
 * ========================================================================== */

#define HISTORY_LEN         120
#define MAX_BOOKMARKS       16
#define DEFAULT_INTERVAL_MS 500
#define MIN_INTERVAL_MS     150
#define MAX_INTERVAL_MS     5000
#define DEFAULT_NOISE_DBM   (-95)
#define GRAPH_MIN_DBM       (-95)
#define GRAPH_MAX_DBM       (-30)
#define NL_BUF_SIZE         65536
#define OUT_BUF_CAP         131072

/* Codici ANSI 256-colori */
#define C_RESET    "\x1b[0m"
#define C_BOLD     "\x1b[1m"
#define C_DIM      "\x1b[2m"
#define C_WHITE    "\x1b[38;5;255m"
#define C_GRAY     "\x1b[38;5;245m"
#define C_DARKGRAY "\x1b[38;5;238m"
#define C_BORDER   "\x1b[38;5;240m"
#define C_CYAN     "\x1b[38;5;51m"
#define C_BLUE     "\x1b[38;5;39m"
#define C_GREEN    "\x1b[38;5;46m"
#define C_LGREEN   "\x1b[38;5;82m"
#define C_YELLOW   "\x1b[38;5;226m"
#define C_ORANGE   "\x1b[38;5;208m"
#define C_RED      "\x1b[38;5;196m"
#define C_MAGENTA  "\x1b[38;5;201m"
#define C_BG_HDR   "\x1b[48;5;235m"

/* ============================================================================
 * Localizzazione IT / EN
 * ========================================================================== */

typedef enum {
    LANG_IT = 0,
    LANG_EN = 1
} UiLang;

typedef struct {
    const char *title;
    const char *st_paused;
    const char *st_connected;
    const char *st_disconnected;
    const char *lbl_iface;
    const char *lbl_refresh;
    const char *lbl_na;
    const char *lbl_hidden;
    const char *lbl_disc_ssid;
    const char *lbl_loc_req;
    const char *lbl_protected;

    const char *grade_exc;
    const char *grade_great;
    const char *grade_good;
    const char *grade_fair;
    const char *grade_weak;
    const char *grade_crit;
    const char *grade_disc;

    const char *no_signal_fmt;
    const char *lbl_qual;
    const char *lbl_noise;
    const char *lbl_avg_drv;
    const char *lbl_peak;
    const char *lbl_ref;
    const char *lbl_collecting;

    const char *jit_stable;
    const char *jit_var;
    const char *jit_unstable;

    const char *base_better;
    const char *base_worse;
    const char *base_same;
    const char *base_prompt;
    const char *lbl_rx_pwr;
    const char *lbl_fspl;
    const char *lbl_tip;
    const char *lbl_scale;
    const char *sc_exc;
    const char *sc_great;
    const char *sc_good;
    const char *sc_fair;
    const char *sc_crit;

    const char *adv_no_conn;
    const char *adv_mimo;
    const char *adv_retry;
    const char *adv_jitter;
    const char *adv_exc;
    const char *adv_good;
    const char *adv_mid;
    const char *adv_weak;

    const char *mimo_hdr_fmt;
    const char *mimo_imbal;
    const char *mimo_bal;
    const char *mimo_fair;
    const char *mimo_unbal;

    const char *graph_title;
    const char *panel_net;
    const char *panel_link;
    const char *lbl_channel;
    const char *lbl_est_tp;
    const char *lbl_live_traffic;
    const char *lbl_uptime_link;
    const char *lbl_losses;
    const char *lbl_mac_local;
    const char *lbl_packets;
    const char *lbl_inactive;
    const char *dur_day;

    const char *bm_title;
    const char *bm_export_hint;
    const char *bm_best;
    const char *csv_filename;
    const char *csv_header;

    const char *foot_save;
    const char *foot_pause;
    const char *foot_quit;

    const char *msg_bm_no_conn;
    const char *msg_bm_saved_fmt;
    const char *msg_csv_err_fmt;
    const char *msg_csv_ok_fmt;
    const char *msg_base_off;
    const char *msg_base_set_fmt;
    const char *msg_reset;
    const char *msg_beep_on;
    const char *msg_beep_off;
    const char *msg_iface_fmt;
    const char *msg_lang_switched;
} UiStrings;

static const UiStrings STR[2] = {
    [LANG_IT] = {
        .title            = "WiFiMeter — Analizzatore Live per Posizionamento Modem & Antenne",
        .st_paused        = "⏸ PAUSA",
        .st_connected     = "● CONNESSO",
        .st_disconnected  = "○ DISCONNESSO",
        .lbl_iface        = "Interfaccia:",
        .lbl_refresh      = "Refresh:",
        .lbl_na           = "N/D",
        .lbl_hidden       = "(Nascosto)",
        .lbl_disc_ssid    = "(Disconnesso)",
        .lbl_loc_req      = "(Posizione/Admin ric.)",
        .lbl_protected    = "Protetto",

        .grade_exc        = "ECCELLENTE",
        .grade_great      = "OTTIMO",
        .grade_good       = "BUONO",
        .grade_fair       = "DISCRETO",
        .grade_weak       = "DEBOLE",
        .grade_crit       = "CRITICO",
        .grade_disc       = "DISCONNESSO",

        .no_signal_fmt    = "NESSUN SEGNALE WI-FI RILEVATO SU %s",
        .lbl_qual         = "Qual:",
        .lbl_noise        = "Noise",
        .lbl_avg_drv      = "Media Driver:",
        .lbl_peak         = "Picco",
        .lbl_ref          = "Rif",
        .lbl_collecting   = "Raccolta statistiche in corso...",

        .jit_stable       = "Stabile",
        .jit_var          = "Variabile",
        .jit_unstable     = "Instabile",

        .base_better      = "▲ MIGLIORE",
        .base_worse       = "▼ PEGGIORE",
        .base_same        = "● UGUALE",
        .base_prompt      = "Premi [b] prima di spostare modem/antenne",
        .lbl_rx_pwr       = "Potenza RX:",
        .lbl_fspl         = "Dist. FSPL:",
        .lbl_tip          = "► Consiglio:",
        .lbl_scale        = "Scala:",
        .sc_exc           = "Ecc",
        .sc_great         = "Ott",
        .sc_good          = "Buo",
        .sc_fair          = "Dis",
        .sc_crit          = "Crit",

        .adv_no_conn      = "Nessuna connessione attiva.",
        .adv_mimo         = "Antenne MIMO sbilanciate: ruota o distanzia le antenne per allineare le catene.",
        .adv_retry        = "Retry alti! Possibili interferenze o riflessioni: prova a spostare il modem o cambiare canale.",
        .adv_jitter       = "Segnale molto instabile (multipath/ostacoli mobili): alza il modem lontano da metalli e muri.",
        .adv_exc          = "Posizione eccellente! Segnale molto forte e ideale per massima velocità.",
        .adv_good         = "Buona posizione. Piccoli aggiustamenti d'altezza/angolo possono guadagnare +3..5 dB.",
        .adv_mid          = "Segnale medio: prova ad alzare il modem, ridurre muri in linea d'aria o orientare antenne.",
        .adv_weak         = "Segnale debole! Avvicina il modem, evita ostacoli spessi o valuta banda 2.4 GHz / mesh.",

        .mimo_hdr_fmt     = "Antenne MIMO (%d catene)",
        .mimo_imbal       = "Sbilanciamento Δ:",
        .mimo_bal         = "BILANCIATO",
        .mimo_fair        = "DISCRETO",
        .mimo_unbal       = "SBILANCIATO!",

        .graph_title      = "Grafico Storico Segnale Live (dBm)",
        .panel_net        = "Rete & Radio",
        .panel_link       = "Velocità & Salute Link",
        .lbl_channel      = "Canale:",
        .lbl_est_tp       = "Throughput Stimato:",
        .lbl_live_traffic = "Traffico Live:",
        .lbl_uptime_link  = "Uptime Link:",
        .lbl_losses       = "Perdite:",
        .lbl_mac_local    = "MAC Locale:",
        .lbl_packets      = "Pacchetti:",
        .lbl_inactive     = "Inattivo",
        .dur_day          = "g",

        .bm_title         = "Posizioni Salvate (Confronto Modem/Antenne)",
        .bm_export_hint   = "Premi [e] per esportare CSV",
        .bm_best          = " ★ MIGLIORE",
        .csv_filename     = "wifimeter_posizioni.csv",
        .csv_header       = "id,ora,ssid,canale,rssi_dbm,media_dbm,picco_dbm,jitter_db,snr_db,tx_mbps,rx_mbps,retry_pct,mimo_delta_db\n",

        .foot_save        = "Salva",
        .foot_pause       = "Pausa",
        .foot_quit        = "Esci",

        .msg_bm_no_conn   = "Impossibile salvare posizione: Wi-Fi non connesso.",
        .msg_bm_saved_fmt = "Posizione #%d salvata (%d dBm, media %.1f dBm).",
        .msg_csv_err_fmt  = "Errore apertura file %s!",
        .msg_csv_ok_fmt   = "Esportato in ./%s",
        .msg_base_off     = "Baseline rimossa.",
        .msg_base_set_fmt = "Baseline fissata a %.1f dBm! Ora sposta modem/antenne.",
        .msg_reset        = "Statistiche e grafico azzerati.",
        .msg_beep_on      = "Avviso acustico su nuovo picco ATTIVATO.",
        .msg_beep_off     = "Avviso acustico DISATTIVATO.",
        .msg_iface_fmt    = "Interfaccia cambiata in %s.",
        .msg_lang_switched= "Lingua impostata su Italiano."
    },
    [LANG_EN] = {
        .title            = "WiFiMeter — Live Wi-Fi Analyzer for Modem & Antenna Placement",
        .st_paused        = "⏸ PAUSED",
        .st_connected     = "● CONNECTED",
        .st_disconnected  = "○ DISCONNECTED",
        .lbl_iface        = "Interface:",
        .lbl_refresh      = "Refresh:",
        .lbl_na           = "N/A",
        .lbl_hidden       = "(Hidden)",
        .lbl_disc_ssid    = "(Disconnected)",
        .lbl_loc_req      = "(Location/Admin req.)",
        .lbl_protected    = "Protected",

        .grade_exc        = "EXCELLENT",
        .grade_great      = "GREAT",
        .grade_good       = "GOOD",
        .grade_fair       = "FAIR",
        .grade_weak       = "WEAK",
        .grade_crit       = "CRITICAL",
        .grade_disc       = "OFFLINE",

        .no_signal_fmt    = "NO WI-FI SIGNAL DETECTED ON %s",
        .lbl_qual         = "Qual:",
        .lbl_noise        = "Noise",
        .lbl_avg_drv      = "Driver Avg:",
        .lbl_peak         = "Peak",
        .lbl_ref          = "Ref",
        .lbl_collecting   = "Collecting statistics...",

        .jit_stable       = "Stable",
        .jit_var          = "Variable",
        .jit_unstable     = "Unstable",

        .base_better      = "▲ BETTER",
        .base_worse       = "▼ WORSE",
        .base_same        = "● SAME",
        .base_prompt      = "Press [b] before moving modem/antennas",
        .lbl_rx_pwr       = "RX Power:",
        .lbl_fspl         = "FSPL Dist:",
        .lbl_tip          = "► Tip:",
        .lbl_scale        = "Scale:",
        .sc_exc           = "Exc",
        .sc_great         = "Grt",
        .sc_good          = "Good",
        .sc_fair          = "Fair",
        .sc_crit          = "Crit",

        .adv_no_conn      = "No active connection.",
        .adv_mimo         = "MIMO antennas unbalanced: rotate or space antennas to align chains.",
        .adv_retry        = "High retries! Possible interference or reflections: try moving modem or changing channel.",
        .adv_jitter       = "Unstable signal (multipath/moving obstacles): raise modem away from metal and walls.",
        .adv_exc          = "Excellent placement! Very strong signal, ideal for peak throughput.",
        .adv_good         = "Good placement. Small height/angle tweaks may gain +3..5 dB.",
        .adv_mid          = "Moderate signal: try raising modem, reducing wall obstructions, or angling antennas.",
        .adv_weak         = "Weak signal! Move closer to modem, avoid thick obstacles, or try 2.4 GHz / mesh.",

        .mimo_hdr_fmt     = "MIMO Antennas (%d chains)",
        .mimo_imbal       = "Imbalance Δ:",
        .mimo_bal         = "BALANCED",
        .mimo_fair        = "FAIR",
        .mimo_unbal       = "UNBALANCED!",

        .graph_title      = "Live Signal History Graph (dBm)",
        .panel_net        = "Network & Radio",
        .panel_link       = "Speed & Link Health",
        .lbl_channel      = "Channel:",
        .lbl_est_tp       = "Est. Throughput:",
        .lbl_live_traffic = "Live Traffic:",
        .lbl_uptime_link  = "Link Uptime:",
        .lbl_losses       = "Losses:",
        .lbl_mac_local    = "Local MAC:",
        .lbl_packets      = "Packets:",
        .lbl_inactive     = "Inactive",
        .dur_day          = "d",

        .bm_title         = "Saved Positions (Modem/Antenna Comparison)",
        .bm_export_hint   = "Press [e] to export CSV",
        .bm_best          = " ★ BEST",
        .csv_filename     = "wifimeter_positions.csv",
        .csv_header       = "id,time,ssid,channel,rssi_dbm,avg_dbm,peak_dbm,jitter_db,snr_db,tx_mbps,rx_mbps,retry_pct,mimo_delta_db\n",

        .foot_save        = "Save",
        .foot_pause       = "Pause",
        .foot_quit        = "Quit",

        .msg_bm_no_conn   = "Cannot save position: Wi-Fi not connected.",
        .msg_bm_saved_fmt = "Position #%d saved (%d dBm, avg %.1f dBm).",
        .msg_csv_err_fmt  = "Failed to open %s!",
        .msg_csv_ok_fmt   = "Exported to ./%s",
        .msg_base_off     = "Baseline cleared.",
        .msg_base_set_fmt = "Baseline locked at %.1f dBm! Now move modem/antennas.",
        .msg_reset        = "Statistics and history cleared.",
        .msg_beep_on      = "Peak signal audio beep ENABLED.",
        .msg_beep_off     = "Audio beep DISABLED.",
        .msg_iface_fmt    = "Switched interface to %s.",
        .msg_lang_switched= "Language switched to English."
    }
};

/* ============================================================================
 * Strutture dati applicazione
 * ========================================================================== */

typedef struct {
    int id;
    char timestamp[16];
    int rssi_dbm;
    double avg_dbm;
    int peak_dbm;
    double jitter_db;
    int snr_db;
    double tx_mbps;
    double rx_mbps;
    double retry_pct;
    int chain_delta;
    char ssid[64];
    int channel;
} PositionBookmark;

typedef struct {
    int history[HISTORY_LEN];
    bool history_valid[HISTORY_LEN];
    int hist_head;
    int hist_count;

    bool has_stats;
    int min_dbm;
    int max_dbm;
    double ema_dbm;
    uint64_t sample_count;
    double welford_mean;
    double welford_m2;

    bool has_baseline;
    double baseline_dbm;
    char baseline_time[16];

    /* Valori precedenti per delta */
    bool has_prev;
    double prev_ts;
    uint64_t prev_rx_bytes;
    uint64_t prev_tx_bytes;
    uint64_t prev_tx_packets;
    uint64_t prev_tx_retries;
    uint64_t prev_survey_active;
    uint64_t prev_survey_busy;

    PositionBookmark bookmarks[MAX_BOOKMARKS];
    int num_bookmarks;
    int next_bookmark_id;

    char status_msg[128];
    double status_msg_until;
} AppStats;

/* Stato globale per segnali e terminale */
static volatile sig_atomic_t g_running = 1;
static volatile sig_atomic_t g_resized = 0;
static bool g_alt_screen = false;
#ifdef _WIN32
static DWORD g_orig_out_mode = 0;
static UINT g_orig_out_cp = 0;
static bool g_win_mode_saved = false;
#else
static struct termios g_orig_termios;
static bool g_raw_mode = false;
#endif

/* ============================================================================
 * Buffer di output per rendering flicker-free
 * ========================================================================== */

typedef struct {
    char *data;
    size_t len;
    size_t cap;
} StrBuf;

static void sb_init(StrBuf *sb, size_t cap) {
    sb->data = malloc(cap);
    sb->len = 0;
    sb->cap = sb->data ? cap : 0;
    if (sb->data) sb->data[0] = '\0';
}

static void sb_free(StrBuf *sb) {
    free(sb->data);
    sb->data = NULL;
    sb->len = sb->cap = 0;
}

static void sb_reset(StrBuf *sb) {
    sb->len = 0;
    if (sb->data) sb->data[0] = '\0';
}

static void sb_append_n(StrBuf *sb, const char *s, size_t n) {
    if (!sb->data || n == 0) return;
    if (sb->len + n + 1 > sb->cap) {
        size_t new_cap = sb->cap * 2;
        while (new_cap < sb->len + n + 1) new_cap *= 2;
        char *p = realloc(sb->data, new_cap);
        if (!p) return;
        sb->data = p;
        sb->cap = new_cap;
    }
    memcpy(sb->data + sb->len, s, n);
    sb->len += n;
    sb->data[sb->len] = '\0';
}

static void sb_append(StrBuf *sb, const char *s) {
    sb_append_n(sb, s, strlen(s));
}

#if defined(__GNUC__) || defined(__clang__)
static void sb_printf(StrBuf *sb, const char *fmt, ...) __attribute__((format(printf, 2, 3)));
#endif
static void sb_printf(StrBuf *sb, const char *fmt, ...) {
    char tmp[1024];
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(tmp, sizeof(tmp), fmt, ap);
    va_end(ap);
    if (n > 0) {
        size_t len = (size_t)n < sizeof(tmp) ? (size_t)n : sizeof(tmp) - 1;
        sb_append_n(sb, tmp, len);
    }
}

static void sb_repeat(StrBuf *sb, const char *s, int count) {
    for (int i = 0; i < count; i++) sb_append(sb, s);
}

/* Calcola larghezza visiva (colonne) ignorando sequenze ANSI CSI */
static int utf8_visual_width(const char *s) {
    int width = 0;
    const unsigned char *p = (const unsigned char *)s;
    while (*p) {
        if (*p == 0x1b && p[1] == '[') {
            p += 2;
            while (*p && !(*p >= 0x40 && *p <= 0x7e)) p++;
            if (*p) p++;
            continue;
        }
        if (*p < 0x80) {
            if (*p >= 0x20) width++;
            p++;
        } else {
            /* Decodifica UTF-8: caratteri a 4 byte (emoji) sono larghi 2, il resto 1 */
            if ((*p & 0xe0) == 0xc0) { p += 2; width += 1; }
            else if ((*p & 0xf0) == 0xe0) { p += 3; width += 1; }
            else if ((*p & 0xf8) == 0xf0) { p += 4; width += 2; }
            else { p++; width += 1; }
        }
    }
    return width;
}

/* Aggiunge stringa paddata (o troncata se eccede visivamente) dentro una cella di larghezza w */
static void sb_append_cell(StrBuf *sb, const char *s, int target_w) {
    int vw = utf8_visual_width(s);
    if (vw <= target_w) {
        sb_append(sb, s);
        for (int i = vw; i < target_w; i++) sb_append_n(sb, " ", 1);
        return;
    }
    /* Troncamento sicuro preservando sequenze ANSI e UTF-8 */
    const unsigned char *p = (const unsigned char *)s;
    int cur = 0;
    int limit = target_w > 1 ? target_w - 1 : target_w;
    while (*p) {
        if (*p == 0x1b && p[1] == '[') {
            const unsigned char *start = p;
            p += 2;
            while (*p && !(*p >= 0x40 && *p <= 0x7e)) p++;
            if (*p) p++;
            sb_append_n(sb, (const char *)start, (size_t)(p - start));
            continue;
        }
        int clen = 1;
        if ((*p & 0xe0) == 0xc0) clen = 2;
        else if ((*p & 0xf0) == 0xe0) clen = 3;
        else if ((*p & 0xf8) == 0xf0) clen = 4;
        if (cur >= limit) break;
        sb_append_n(sb, (const char *)p, (size_t)clen);
        p += clen;
        cur++;
    }
    if (target_w > 1) {
        sb_append(sb, "…");
        cur++;
    }
    sb_append(sb, C_RESET);
    for (int i = cur; i < target_w; i++) sb_append_n(sb, " ", 1);
}

/* ============================================================================
 * Utilità tempo, terminale portabile (Linux / macOS / Windows) e conversioni RF
 * ========================================================================== */

static void term_write(const char *data, size_t len) {
    if (!data || len == 0) return;
#ifdef _WIN32
    HANDLE hOut = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD mode = 0;
    if (hOut != INVALID_HANDLE_VALUE && GetConsoleMode(hOut, &mode)) {
        DWORD written = 0;
        WriteFile(hOut, data, (DWORD)len, &written, NULL);
    } else {
        (void)fwrite(data, 1, len, stdout);
        fflush(stdout);
    }
#else
    (void)!write(STDOUT_FILENO, data, len);
#endif
}

static double now_monotonic(void) {
#ifdef _WIN32
    static LARGE_INTEGER freq = {0};
    if (freq.QuadPart == 0) QueryPerformanceFrequency(&freq);
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    return (freq.QuadPart > 0) ? ((double)now.QuadPart / (double)freq.QuadPart) : 0.0;
#else
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec + (double)ts.tv_nsec * 1e-9;
#endif
}

static void format_wall_time(char *buf, size_t sz) {
    time_t t = time(NULL);
    struct tm tm;
#ifdef _WIN32
    localtime_s(&tm, &t);
#else
    localtime_r(&t, &tm);
#endif
    strftime(buf, sz, "%H:%M:%S", &tm);
}

#ifdef _WIN32
static BOOL WINAPI win_ctrl_handler(DWORD ctrl_type) {
    if (ctrl_type == CTRL_C_EVENT || ctrl_type == CTRL_BREAK_EVENT || ctrl_type == CTRL_CLOSE_EVENT) {
        g_running = 0;
        return TRUE;
    }
    return FALSE;
}

static void term_restore(void) {
    if (g_alt_screen) {
        const char *seq = "\x1b[?25h\x1b[0m\x1b[?1049l";
        term_write(seq, strlen(seq));
        g_alt_screen = false;
    }
    if (g_win_mode_saved) {
        HANDLE hOut = GetStdHandle(STD_OUTPUT_HANDLE);
        if (hOut != INVALID_HANDLE_VALUE) SetConsoleMode(hOut, g_orig_out_mode);
        g_win_mode_saved = false;
    }
    if (g_orig_out_cp) {
        SetConsoleOutputCP(g_orig_out_cp);
        g_orig_out_cp = 0;
    }
}

static void term_enter_ui(void) {
    HANDLE hOut = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD mode = 0;
    if (!g_orig_out_cp) g_orig_out_cp = GetConsoleOutputCP();
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
    if (hOut != INVALID_HANDLE_VALUE && GetConsoleMode(hOut, &mode)) {
        g_orig_out_mode = mode;
        g_win_mode_saved = true;
        SetConsoleMode(hOut, mode | ENABLE_PROCESSED_OUTPUT | ENABLE_VIRTUAL_TERMINAL_PROCESSING);
        SetConsoleTitleW(L"WiFiMeter");
        const char *seq = "\x1b[?1049h\x1b[?25l\x1b[2J\x1b[H";
        term_write(seq, strlen(seq));
        g_alt_screen = true;
    }
    SetConsoleCtrlHandler(win_ctrl_handler, TRUE);
}

static void get_term_size(int *cols, int *rows) {
    CONSOLE_SCREEN_BUFFER_INFO csbi;
    HANDLE hOut = GetStdHandle(STD_OUTPUT_HANDLE);
    if (hOut != INVALID_HANDLE_VALUE && GetConsoleScreenBufferInfo(hOut, &csbi)) {
        *cols = csbi.srWindow.Right - csbi.srWindow.Left + 1;
        *rows = csbi.srWindow.Bottom - csbi.srWindow.Top + 1;
        if (*cols > 0 && *rows > 0) return;
    }
    *cols = 112;
    *rows = 36;
}

static bool wait_for_key(double wait_s, char *out_ch) {
    int ms = (int)(wait_s * 1000.0);
    if (ms < 10) ms = 10;
    int elapsed = 0;
    while (elapsed < ms && g_running) {
        if (_kbhit()) {
            int k = _getch();
            if (k == 0 || k == 0xE0) {
                (void)_getch(); /* ignore extended key prefix */
                return false;
            }
            *out_ch = (char)k;
            return true;
        }
        Sleep(15);
        elapsed += 15;
    }
    return false;
}
#else
static void handle_signal(int sig) {
    if (sig == SIGWINCH) {
        g_resized = 1;
    } else {
        g_running = 0;
    }
}

static void term_restore(void) {
    if (g_raw_mode) {
        tcsetattr(STDIN_FILENO, TCSAFLUSH, &g_orig_termios);
        g_raw_mode = false;
    }
    if (g_alt_screen) {
        const char *seq = "\x1b[?25h\x1b[0m\x1b[?1049l";
        term_write(seq, strlen(seq));
        g_alt_screen = false;
    }
}

static void term_enter_ui(void) {
    if (isatty(STDIN_FILENO) && tcgetattr(STDIN_FILENO, &g_orig_termios) == 0) {
        struct termios raw = g_orig_termios;
        raw.c_lflag &= ~(tcflag_t)(ICANON | ECHO);
        raw.c_cc[VMIN] = 0;
        raw.c_cc[VTIME] = 0;
        if (tcsetattr(STDIN_FILENO, TCSAFLUSH, &raw) == 0) {
            g_raw_mode = true;
        }
    }
    if (isatty(STDOUT_FILENO)) {
        const char *seq = "\x1b[?1049h\x1b[?25l\x1b[2J\x1b[H";
        term_write(seq, strlen(seq));
        g_alt_screen = true;
    }
}

static void get_term_size(int *cols, int *rows) {
    struct winsize ws;
    if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &ws) == 0 && ws.ws_col > 0 && ws.ws_row > 0) {
        *cols = ws.ws_col;
        *rows = ws.ws_row;
    } else {
        *cols = 112;
        *rows = 36;
    }
}

static bool wait_for_key(double wait_s, char *out_ch) {
    fd_set rfds;
    FD_ZERO(&rfds);
    FD_SET(STDIN_FILENO, &rfds);
    struct timeval tv;
    tv.tv_sec = (time_t)wait_s;
    tv.tv_usec = (suseconds_t)((wait_s - (double)tv.tv_sec) * 1e6);

    int sel = select(STDIN_FILENO + 1, &rfds, NULL, NULL, &tv);
    if (sel > 0 && FD_ISSET(STDIN_FILENO, &rfds)) {
        if (read(STDIN_FILENO, out_ch, 1) == 1) return true;
    }
    return false;
}
#endif

#if defined(__linux__) || defined(_WIN32)
/* Frequenza MHz -> Numero Canale Wi-Fi (2.4 / 5 / 6 GHz) */
static int freq_to_channel(uint32_t freq) {
    if (freq == 2484) return 14;
    if (freq >= 2412 && freq <= 2472) return (int)((freq - 2407) / 5);
    if (freq >= 5180 && freq <= 5885) return (int)((freq - 5000) / 5);
    if (freq == 5935) return 2;
    if (freq >= 5955 && freq <= 7115) return (int)((freq - 5950) / 5);
    return 0;
}
#endif

static const char *freq_to_band(uint32_t freq) {
    if (freq >= 5925) return "6 GHz";
    if (freq >= 4900) return "5 GHz";
    if (freq >= 2400) return "2.4 GHz";
    return "N/D";
}

/* dBm -> Percentuale Qualità 0..100 (curva realistica standard Wi-Fi) */
static int dbm_to_quality(int dbm) {
    if (dbm <= -100) return 0;
    if (dbm >= -45) return 100;
    /* Mappatura lineare pulita da -95 dBm (0%) a -45 dBm (100%) */
    int q = (int)lround(((double)(dbm - (-95)) / 50.0) * 100.0);
    if (q < 0) q = 0;
    if (q > 100) q = 100;
    return q;
}

/* dBm -> Tacche 0..5 per icona Wi-Fi */
static int dbm_to_bars(int dbm) {
    if (dbm >= -52) return 5;
    if (dbm >= -62) return 4;
    if (dbm >= -70) return 3;
    if (dbm >= -78) return 2;
    if (dbm >= -88) return 1;
    return 0;
}

static const char *dbm_to_color(int dbm) {
    if (dbm >= -52) return C_CYAN;
    if (dbm >= -62) return C_GREEN;
    if (dbm >= -70) return C_LGREEN;
    if (dbm >= -78) return C_YELLOW;
    if (dbm >= -85) return C_ORANGE;
    return C_RED;
}

static const char *dbm_to_label(int dbm, UiLang lang) {
    const UiStrings *s = &STR[lang];
    if (dbm >= -52) return s->grade_exc;
    if (dbm >= -62) return s->grade_great;
    if (dbm >= -70) return s->grade_good;
    if (dbm >= -78) return s->grade_fair;
    if (dbm >= -85) return s->grade_weak;
    return s->grade_crit;
}

static const char *placement_advice(const WifiMetrics *m, double jitter, UiLang lang) {
    const UiStrings *s = &STR[lang];
    if (!m->connected || !m->has_signal) return s->adv_no_conn;
    int dbm = m->signal_dbm;
    if (m->num_chains >= 2) {
        int cmin = m->chain_signal[0], cmax = m->chain_signal[0];
        for (int i = 1; i < m->num_chains; i++) {
            if (m->chain_signal[i] < cmin) cmin = m->chain_signal[i];
            if (m->chain_signal[i] > cmax) cmax = m->chain_signal[i];
        }
        if (cmax - cmin >= 6) return s->adv_mimo;
    }
    if (m->live_retry_pct >= 20.0) return s->adv_retry;
    if (jitter >= 3.5) return s->adv_jitter;
    if (dbm >= -55) return s->adv_exc;
    if (dbm >= -65) return s->adv_good;
    if (dbm >= -74) return s->adv_mid;
    return s->adv_weak;
}

/* Conversione dBm -> Potenza leggibile (pW / nW / uW) */
static void format_power_watts(int dbm, char *buf, size_t sz) {
    double mw = pow(10.0, (double)dbm / 10.0);
    if (mw >= 1.0) {
        snprintf(buf, sz, "%.2f mW", mw);
    } else if (mw >= 1e-3) {
        snprintf(buf, sz, "%.2f µW", mw * 1e3);
    } else if (mw >= 1e-6) {
        snprintf(buf, sz, "%.2f nW", mw * 1e6);
    } else {
        snprintf(buf, sz, "%.1f pW", mw * 1e9);
    }
}

/* Stima distanza equivalente in spazio libero (FSPL, assumendo EIRP tipico 20 dBm) */
static double estimate_fspl_meters(int rssi_dbm, uint32_t freq_mhz) {
    if (freq_mhz == 0) freq_mhz = 5180;
    double tx_eirp = (freq_mhz >= 5000) ? 20.0 : 18.0;
    double fspl = tx_eirp - (double)rssi_dbm;
    /* FSPL(dB) = 20*log10(d_m) + 20*log10(f_MHz) - 27.55 */
    double exp_val = (fspl - 20.0 * log10((double)freq_mhz) + 27.55) / 20.0;
    double d = pow(10.0, exp_val);
    if (d < 0.2) d = 0.2;
    if (d > 999.0) d = 999.0;
    return d;
}

static void format_throughput(double bps, char *buf, size_t sz) {
    double bytes_s = bps / 8.0;
    if (bytes_s >= 1024.0 * 1024.0) {
        snprintf(buf, sz, "%.2f MB/s", bytes_s / (1024.0 * 1024.0));
    } else if (bytes_s >= 1024.0) {
        snprintf(buf, sz, "%.1f KB/s", bytes_s / 1024.0);
    } else {
        snprintf(buf, sz, "%.0f B/s", bytes_s);
    }
}

static void format_duration(uint32_t secs, UiLang lang, char *buf, size_t sz) {
    uint32_t d = secs / 86400;
    uint32_t h = (secs % 86400) / 3600;
    uint32_t m = (secs % 3600) / 60;
    uint32_t s = secs % 60;
    if (d > 0) snprintf(buf, sz, "%u%s %02uh %02um", d, STR[lang].dur_day, h, m);
    else if (h > 0) snprintf(buf, sz, "%uh %02um %02us", h, m, s);
    else snprintf(buf, sz, "%um %02us", m, s);
}

static const char *detect_wifi_standard(const RateInfo *tx, const RateInfo *rx, UiLang lang) {
    if (tx->is_eht || rx->is_eht) return "Wi-Fi 7 (802.11be EHT)";
    if (tx->is_he  || rx->is_he)  return "Wi-Fi 6 (802.11ax HE)";
    if (tx->is_vht || rx->is_vht) return "Wi-Fi 5 (802.11ac VHT)";
    if (tx->is_ht  || rx->is_ht)  return "Wi-Fi 4 (802.11n HT)";
    if (tx->has_phy || rx->has_phy) return "802.11a/b/g (Legacy)";
    return STR[lang].lbl_na;
}

static void format_rate_detail(const RateInfo *r, UiLang lang, char *buf, size_t sz) {
    if (!r->valid) {
        snprintf(buf, sz, "%s", STR[lang].lbl_na);
        return;
    }
    const char *gen = r->is_eht ? "EHT" : r->is_he ? "HE" : r->is_vht ? "VHT" : r->is_ht ? "HT" : "Legacy";
    const char *gi = "";
    if (r->is_he || r->is_eht) {
        if (r->gi_code == 0) gi = " · GI 0.8µs";
        else if (r->gi_code == 1) gi = " · GI 1.6µs";
        else if (r->gi_code == 2) gi = " · GI 3.2µs";
    } else if (r->short_gi) {
        gi = " · SGI";
    }

    if (r->has_mcs && r->has_nss) {
        snprintf(buf, sz, "%.1f Mbps (%s-MCS%u · %ux%u · %uMHz%s)",
                 r->mbps, gen, r->mcs, r->nss, r->nss, r->width_mhz ? r->width_mhz : 20, gi);
    } else if (r->has_mcs) {
        snprintf(buf, sz, "%.1f Mbps (%s-MCS%u · %uMHz%s)",
                 r->mbps, gen, r->mcs, r->width_mhz ? r->width_mhz : 20, gi);
    } else if (r->has_phy && r->width_mhz > 0) {
        snprintf(buf, sz, "%.1f Mbps (%s · %uMHz)", r->mbps, gen, r->width_mhz);
    } else if (r->has_phy) {
        snprintf(buf, sz, "%.1f Mbps (%s)", r->mbps, gen);
    } else if (r->width_mhz > 0) {
        snprintf(buf, sz, "%.1f Mbps (%uMHz)", r->mbps, r->width_mhz);
    } else {
        snprintf(buf, sz, "%.1f Mbps", r->mbps);
    }
}

/* ============================================================================
 * Platform Backends (Linux nl80211 / Windows Native Wi-Fi / macOS CoreWLAN)
 * ========================================================================== */

#ifdef __linux__

static bool is_wireless_iface(const char *name) {
    char path[320];
    int n = snprintf(path, sizeof(path), "/sys/class/net/%s/wireless", name);
    if (n > 0 && (size_t)n < sizeof(path) && access(path, F_OK) == 0) return true;
    n = snprintf(path, sizeof(path), "/sys/class/net/%s/phy80211", name);
    return (n > 0 && (size_t)n < sizeof(path) && access(path, F_OK) == 0);
}

static int discover_wifi_interfaces(char ifaces[MAX_IFACES][WM_IFNAME_LEN]) {
    DIR *dir = opendir("/sys/class/net");
    if (!dir) return 0;
    int count = 0;
    struct dirent *ent;
    while ((ent = readdir(dir)) != NULL && count < MAX_IFACES) {
        if (ent->d_name[0] == '.') continue;
        if (strlen(ent->d_name) >= WM_IFNAME_LEN) continue;
        if (is_wireless_iface(ent->d_name)) {
            memcpy(ifaces[count], ent->d_name, strlen(ent->d_name) + 1);
            count++;
        }
    }
    closedir(dir);
    return count;
}

static void read_iface_driver(const char *ifname, char *driver, size_t sz) {
    snprintf(driver, sz, "N/D");
    char path[320];
    snprintf(path, sizeof(path), "/sys/class/net/%s/device/uevent", ifname);
    FILE *f = fopen(path, "r");
    if (!f) return;
    char line[256];
    while (fgets(line, sizeof(line), f)) {
        if (strncmp(line, "DRIVER=", 7) == 0) {
            char *val = line + 7;
            char *nl = strchr(val, '\n');
            if (nl) *nl = '\0';
            snprintf(driver, sz, "%.*s", (int)(sz - 1), val);
            break;
        }
    }
    fclose(f);
}

static void read_iface_ipv4(const char *ifname, char *ip_buf, size_t sz) {
    snprintf(ip_buf, sz, "N/D");
    struct ifaddrs *ifaddr = NULL;
    if (getifaddrs(&ifaddr) != 0) return;
    for (struct ifaddrs *ifa = ifaddr; ifa != NULL; ifa = ifa->ifa_next) {
        if (!ifa->ifa_addr || ifa->ifa_addr->sa_family != AF_INET) continue;
        if (strcmp(ifa->ifa_name, ifname) == 0) {
            struct sockaddr_in *sin = (struct sockaddr_in *)ifa->ifa_addr;
            inet_ntop(AF_INET, &sin->sin_addr, ip_buf, (socklen_t)sz);
            break;
        }
    }
    freeifaddrs(ifaddr);
}

static void read_iface_gateway(const char *ifname, char *gw_buf, size_t sz) {
    snprintf(gw_buf, sz, "N/D");
    FILE *f = fopen("/proc/net/route", "r");
    if (!f) return;
    char line[256];
    if (!fgets(line, sizeof(line), f)) {
        fclose(f);
        return;
    }
    while (fgets(line, sizeof(line), f)) {
        char iface[64];
        unsigned long dest = 0, gw = 0;
        if (sscanf(line, "%63s %lx %lx", iface, &dest, &gw) == 3) {
            if (strcmp(iface, ifname) == 0 && dest == 0 && gw != 0) {
                struct in_addr addr;
                addr.s_addr = (uint32_t)gw;
                inet_ntop(AF_INET, &addr, gw_buf, (socklen_t)sz);
                break;
            }
        }
    }
    fclose(f);
}

/* ============================================================================
 * Motore Pure C Linux Generic Netlink (nl80211) — Zero dipendenze esterne!
 * ========================================================================== */

typedef struct {
    int sock;
    uint16_t family_id;
    uint32_t seq;
    uint8_t *rx_buf;
} NlContext;

static void nl_close(NlContext *ctx) {
    if (ctx->sock >= 0) close(ctx->sock);
    free(ctx->rx_buf);
    ctx->sock = -1;
    ctx->rx_buf = NULL;
}

static void nl_put_attr(struct nlmsghdr *nlh, uint16_t type, const void *data, size_t len) {
    struct nlattr *nla = (struct nlattr *)((char *)nlh + NLMSG_ALIGN(nlh->nlmsg_len));
    nla->nla_type = type;
    nla->nla_len = (uint16_t)(NLA_HDRLEN + len);
    if (len > 0 && data) {
        memcpy((char *)nla + NLA_HDRLEN, data, len);
    }
    nlh->nlmsg_len = (uint32_t)(NLMSG_ALIGN(nlh->nlmsg_len) + NLA_ALIGN(nla->nla_len));
}

typedef void (*nl_msg_cb)(struct nlmsghdr *nlh, void *userdata);

static int nl_send_and_recv(NlContext *ctx, struct nlmsghdr *req, bool is_dump, nl_msg_cb cb, void *userdata) {
    req->nlmsg_seq = ++ctx->seq;
    req->nlmsg_pid = 0;

    struct sockaddr_nl dst;
    memset(&dst, 0, sizeof(dst));
    dst.nl_family = AF_NETLINK;

    if (sendto(ctx->sock, req, req->nlmsg_len, 0, (struct sockaddr *)&dst, sizeof(dst)) < 0) {
        return -errno;
    }

    bool done = false;
    while (!done) {
        ssize_t rlen = recv(ctx->sock, ctx->rx_buf, NL_BUF_SIZE, 0);
        if (rlen < 0) {
            if (errno == EINTR) continue;
            return -errno;
        }
        if (rlen == 0) break;

        struct nlmsghdr *nlh = (struct nlmsghdr *)ctx->rx_buf;
        size_t rem = (size_t)rlen;
        while (NLMSG_OK(nlh, rem)) {
            if (nlh->nlmsg_seq != req->nlmsg_seq) {
                nlh = NLMSG_NEXT(nlh, rem);
                continue;
            }
            if (nlh->nlmsg_type == NLMSG_DONE) {
                done = true;
                break;
            }
            if (nlh->nlmsg_type == NLMSG_ERROR) {
                struct nlmsgerr *err = (struct nlmsgerr *)NLMSG_DATA(nlh);
                if (err->error == 0) {
                    done = true;
                    break;
                }
                return err->error;
            }
            if (cb) cb(nlh, userdata);
            if (!is_dump && !(nlh->nlmsg_flags & NLM_F_MULTI)) {
                done = true;
                break;
            }
            nlh = NLMSG_NEXT(nlh, rem);
        }
    }
    return 0;
}

static void cb_genl_family(struct nlmsghdr *nlh, void *userdata) {
    uint16_t *fam_id = (uint16_t *)userdata;
    if (nlh->nlmsg_len < NLMSG_HDRLEN + GENL_HDRLEN) return;
    struct nlattr *nla = (struct nlattr *)((char *)NLMSG_DATA(nlh) + GENL_HDRLEN);
    int rem = (int)(nlh->nlmsg_len - NLMSG_HDRLEN - GENL_HDRLEN);
    while (rem >= (int)sizeof(struct nlattr) &&
           nla->nla_len >= sizeof(struct nlattr) &&
           nla->nla_len <= (unsigned int)rem) {
        uint16_t type = nla->nla_type & NLA_TYPE_MASK;
        void *data = (char *)nla + NLA_HDRLEN;
        int dlen = (int)nla->nla_len - NLA_HDRLEN;
        if (type == CTRL_ATTR_FAMILY_ID && dlen >= 2) {
            memcpy(fam_id, data, sizeof(uint16_t));
        }
        int step = NLA_ALIGN(nla->nla_len);
        nla = (struct nlattr *)((char *)nla + step);
        rem -= step;
    }
}

static bool nl_init(NlContext *ctx) {
    memset(ctx, 0, sizeof(*ctx));
    ctx->sock = socket(AF_NETLINK, SOCK_RAW | SOCK_CLOEXEC, NETLINK_GENERIC);
    if (ctx->sock < 0) return false;

    struct timeval tv = { .tv_sec = 0, .tv_usec = 500000 };
    setsockopt(ctx->sock, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));

    int rcvbuf = 131072;
    setsockopt(ctx->sock, SOL_SOCKET, SO_RCVBUF, &rcvbuf, sizeof(rcvbuf));

    struct sockaddr_nl sa;
    memset(&sa, 0, sizeof(sa));
    sa.nl_family = AF_NETLINK;
    if (bind(ctx->sock, (struct sockaddr *)&sa, sizeof(sa)) < 0) {
        nl_close(ctx);
        return false;
    }

    ctx->rx_buf = malloc(NL_BUF_SIZE);
    if (!ctx->rx_buf) {
        nl_close(ctx);
        return false;
    }

    /* Risolvi family ID di "nl80211" */
    uint8_t msg[256];
    memset(msg, 0, sizeof(msg));
    struct nlmsghdr *nlh = (struct nlmsghdr *)msg;
    nlh->nlmsg_len = NLMSG_HDRLEN + GENL_HDRLEN;
    nlh->nlmsg_type = GENL_ID_CTRL;
    nlh->nlmsg_flags = NLM_F_REQUEST;

    struct genlmsghdr *genl = (struct genlmsghdr *)NLMSG_DATA(nlh);
    genl->cmd = CTRL_CMD_GETFAMILY;
    genl->version = 1;

    const char *name = "nl80211";
    nl_put_attr(nlh, CTRL_ATTR_FAMILY_NAME, name, strlen(name) + 1);

    uint16_t fam = 0;
    if (nl_send_and_recv(ctx, nlh, false, cb_genl_family, &fam) < 0 || fam == 0) {
        nl_close(ctx);
        return false;
    }
    ctx->family_id = fam;
    return true;
}

/* Parsing attributo nested NL80211_RATE_INFO */
static void parse_rate_info(void *buf, int len, RateInfo *r) {
    memset(r, 0, sizeof(*r));
    struct nlattr *nla = (struct nlattr *)buf;
    int rem = len;
    while (rem >= (int)sizeof(struct nlattr) &&
           nla->nla_len >= sizeof(struct nlattr) &&
           nla->nla_len <= (unsigned int)rem) {
        uint16_t type = nla->nla_type & NLA_TYPE_MASK;
        void *data = (char *)nla + NLA_HDRLEN;
        int dlen = (int)nla->nla_len - NLA_HDRLEN;
        switch (type) {
            case NL80211_RATE_INFO_BITRATE:
                if (dlen >= 2 && !r->valid) {
                    uint16_t v;
                    memcpy(&v, data, 2);
                    r->mbps = (double)v / 10.0;
                    r->valid = true;
                }
                break;
            case NL80211_RATE_INFO_BITRATE32:
                if (dlen >= 4) {
                    uint32_t v;
                    memcpy(&v, data, 4);
                    r->mbps = (double)v / 10.0;
                    r->valid = true;
                }
                break;
            case NL80211_RATE_INFO_MCS:
                if (dlen >= 1) {
                    r->mcs = *(uint8_t *)data;
                    r->has_mcs = true;
                    r->is_ht = true;
                }
                break;
            case NL80211_RATE_INFO_VHT_MCS:
                if (dlen >= 1) {
                    r->mcs = *(uint8_t *)data;
                    r->has_mcs = true;
                    r->is_vht = true;
                }
                break;
            case NL80211_RATE_INFO_VHT_NSS:
                if (dlen >= 1) {
                    r->nss = *(uint8_t *)data;
                    r->has_nss = true;
                }
                break;
            case NL80211_RATE_INFO_HE_MCS:
                if (dlen >= 1) {
                    r->mcs = *(uint8_t *)data;
                    r->has_mcs = true;
                    r->is_he = true;
                }
                break;
            case NL80211_RATE_INFO_HE_NSS:
                if (dlen >= 1) {
                    r->nss = *(uint8_t *)data;
                    r->has_nss = true;
                }
                break;
            case NL80211_RATE_INFO_HE_GI:
                if (dlen >= 1) r->gi_code = *(int8_t *)data;
                break;
#ifdef NL80211_RATE_INFO_EHT_MCS
            case NL80211_RATE_INFO_EHT_MCS:
                if (dlen >= 1) {
                    r->mcs = *(uint8_t *)data;
                    r->has_mcs = true;
                    r->is_eht = true;
                }
                break;
            case NL80211_RATE_INFO_EHT_NSS:
                if (dlen >= 1) {
                    r->nss = *(uint8_t *)data;
                    r->has_nss = true;
                }
                break;
            case NL80211_RATE_INFO_EHT_GI:
                if (dlen >= 1) r->gi_code = *(int8_t *)data;
                break;
#endif
            case NL80211_RATE_INFO_SHORT_GI:
                r->short_gi = true;
                break;
            case NL80211_RATE_INFO_40_MHZ_WIDTH:
                r->width_mhz = 40;
                break;
            case NL80211_RATE_INFO_80_MHZ_WIDTH:
                r->width_mhz = 80;
                break;
            case NL80211_RATE_INFO_160_MHZ_WIDTH:
                r->width_mhz = 160;
                break;
#ifdef NL80211_RATE_INFO_320_MHZ_WIDTH
            case NL80211_RATE_INFO_320_MHZ_WIDTH:
                r->width_mhz = 320;
                break;
#endif
            default:
                break;
        }
        int step = NLA_ALIGN(nla->nla_len);
        nla = (struct nlattr *)((char *)nla + step);
        rem -= step;
    }
    if (r->valid) {
        r->has_phy = true;
        if (r->width_mhz == 0) r->width_mhz = 20;
    }
}

static void parse_chain_signal(void *buf, int len, int out[MAX_CHAINS], int *out_count) {
    *out_count = 0;
    struct nlattr *nla = (struct nlattr *)buf;
    int rem = len;
    while (rem >= (int)sizeof(struct nlattr) &&
           nla->nla_len >= sizeof(struct nlattr) &&
           nla->nla_len <= (unsigned int)rem &&
           *out_count < MAX_CHAINS) {
        int dlen = (int)nla->nla_len - NLA_HDRLEN;
        if (dlen >= 1) {
            out[*out_count] = (int)(*(int8_t *)((char *)nla + NLA_HDRLEN));
            (*out_count)++;
        }
        int step = NLA_ALIGN(nla->nla_len);
        nla = (struct nlattr *)((char *)nla + step);
        rem -= step;
    }
}

static void parse_bss_param(void *buf, int len, WifiMetrics *m) {
    struct nlattr *nla = (struct nlattr *)buf;
    int rem = len;
    while (rem >= (int)sizeof(struct nlattr) &&
           nla->nla_len >= sizeof(struct nlattr) &&
           nla->nla_len <= (unsigned int)rem) {
        uint16_t type = nla->nla_type & NLA_TYPE_MASK;
        void *data = (char *)nla + NLA_HDRLEN;
        int dlen = (int)nla->nla_len - NLA_HDRLEN;
        if (type == NL80211_STA_BSS_PARAM_DTIM_PERIOD && dlen >= 1) {
            m->dtim_period = *(uint8_t *)data;
            m->has_bss_param = true;
        } else if (type == NL80211_STA_BSS_PARAM_BEACON_INTERVAL && dlen >= 2) {
            memcpy(&m->beacon_interval, data, 2);
            m->has_bss_param = true;
        }
        int step = NLA_ALIGN(nla->nla_len);
        nla = (struct nlattr *)((char *)nla + step);
        rem -= step;
    }
}

static uint16_t chan_width_enum_to_mhz(uint32_t w) {
    switch (w) {
        case NL80211_CHAN_WIDTH_20_NOHT:
        case NL80211_CHAN_WIDTH_20:    return 20;
        case NL80211_CHAN_WIDTH_40:    return 40;
        case NL80211_CHAN_WIDTH_80:    return 80;
        case NL80211_CHAN_WIDTH_80P80: return 160;
        case NL80211_CHAN_WIDTH_160:   return 160;
#ifdef NL80211_CHAN_WIDTH_320
        case NL80211_CHAN_WIDTH_320:   return 320;
#endif
        default:                       return 0;
    }
}

static void cb_get_interface(struct nlmsghdr *nlh, void *userdata) {
    WifiMetrics *m = (WifiMetrics *)userdata;
    if (nlh->nlmsg_len < NLMSG_HDRLEN + GENL_HDRLEN) return;
    struct nlattr *nla = (struct nlattr *)((char *)NLMSG_DATA(nlh) + GENL_HDRLEN);
    int rem = (int)(nlh->nlmsg_len - NLMSG_HDRLEN - GENL_HDRLEN);
    while (rem >= (int)sizeof(struct nlattr) &&
           nla->nla_len >= sizeof(struct nlattr) &&
           nla->nla_len <= (unsigned int)rem) {
        uint16_t type = nla->nla_type & NLA_TYPE_MASK;
        void *data = (char *)nla + NLA_HDRLEN;
        int dlen = (int)nla->nla_len - NLA_HDRLEN;
        switch (type) {
            case NL80211_ATTR_SSID: {
                int slen = dlen < (int)sizeof(m->ssid) - 1 ? dlen : (int)sizeof(m->ssid) - 1;
                memcpy(m->ssid, data, (size_t)slen);
                m->ssid[slen] = '\0';
                break;
            }
            case NL80211_ATTR_MAC:
                if (dlen == 6) {
                    const uint8_t *b = (const uint8_t *)data;
                    snprintf(m->mac_str, sizeof(m->mac_str),
                             "%02x:%02x:%02x:%02x:%02x:%02x",
                             b[0], b[1], b[2], b[3], b[4], b[5]);
                }
                break;
            case NL80211_ATTR_IFTYPE:
                if (dlen >= 4) memcpy(&m->iftype, data, 4);
                break;
            case NL80211_ATTR_WIPHY_FREQ:
                if (dlen >= 4) {
                    memcpy(&m->freq_mhz, data, 4);
                    m->channel = freq_to_channel(m->freq_mhz);
                }
                break;
            case NL80211_ATTR_CENTER_FREQ1:
                if (dlen >= 4) memcpy(&m->center_freq1_mhz, data, 4);
                break;
            case NL80211_ATTR_CHANNEL_WIDTH:
                if (dlen >= 4) {
                    uint32_t w;
                    memcpy(&w, data, 4);
                    m->chan_width_mhz = chan_width_enum_to_mhz(w);
                }
                break;
            case NL80211_ATTR_WIPHY_TX_POWER_LEVEL:
                if (dlen >= 4) {
                    uint32_t mbm;
                    memcpy(&mbm, data, 4);
                    m->tx_power_dbm = (double)mbm / 100.0;
                    m->has_tx_power = true;
                }
                break;
            default:
                break;
        }
        int step = NLA_ALIGN(nla->nla_len);
        nla = (struct nlattr *)((char *)nla + step);
        rem -= step;
    }
    m->from_nl80211 = true;
}

static void parse_sta_info(void *buf, int len, WifiMetrics *m) {
    struct nlattr *nla = (struct nlattr *)buf;
    int rem = len;
    bool has_rx64 = false, has_tx64 = false;
    while (rem >= (int)sizeof(struct nlattr) &&
           nla->nla_len >= sizeof(struct nlattr) &&
           nla->nla_len <= (unsigned int)rem) {
        uint16_t type = nla->nla_type & NLA_TYPE_MASK;
        void *data = (char *)nla + NLA_HDRLEN;
        int dlen = (int)nla->nla_len - NLA_HDRLEN;
        switch (type) {
            case NL80211_STA_INFO_SIGNAL:
                if (dlen >= 1) {
                    m->signal_dbm = (int)(*(int8_t *)data);
                    m->has_signal = true;
                }
                break;
            case NL80211_STA_INFO_SIGNAL_AVG:
                if (dlen >= 1) {
                    m->signal_avg_dbm = (int)(*(int8_t *)data);
                    m->has_signal_avg = true;
                }
                break;
            case NL80211_STA_INFO_ACK_SIGNAL:
                if (dlen >= 1) {
                    m->ack_signal_dbm = (int)(*(int8_t *)data);
                    m->has_ack_signal = true;
                }
                break;
            case NL80211_STA_INFO_ACK_SIGNAL_AVG:
                if (dlen >= 1) {
                    m->ack_signal_avg_dbm = (int)(*(int8_t *)data);
                    m->has_ack_signal_avg = true;
                }
                break;
            case NL80211_STA_INFO_BEACON_SIGNAL_AVG:
                if (dlen >= 1) {
                    m->beacon_signal_dbm = (int)(*(int8_t *)data);
                    m->has_beacon_signal = true;
                }
                break;
            case NL80211_STA_INFO_CHAIN_SIGNAL:
                parse_chain_signal(data, dlen, m->chain_signal, &m->num_chains);
                break;
            case NL80211_STA_INFO_CHAIN_SIGNAL_AVG:
                parse_chain_signal(data, dlen, m->chain_signal_avg, &m->num_chains_avg);
                break;
            case NL80211_STA_INFO_TX_BITRATE:
                parse_rate_info(data, dlen, &m->tx_rate);
                break;
            case NL80211_STA_INFO_RX_BITRATE:
                parse_rate_info(data, dlen, &m->rx_rate);
                break;
            case NL80211_STA_INFO_EXPECTED_THROUGHPUT:
                if (dlen >= 4) {
                    uint32_t kbps;
                    memcpy(&kbps, data, 4);
                    m->expected_tp_mbps = (double)kbps / 1000.0;
                    m->has_expected_tp = true;
                }
                break;
            case NL80211_STA_INFO_RX_BYTES64:
                if (dlen >= 8) { memcpy(&m->rx_bytes, data, 8); has_rx64 = true; }
                break;
            case NL80211_STA_INFO_TX_BYTES64:
                if (dlen >= 8) { memcpy(&m->tx_bytes, data, 8); has_tx64 = true; }
                break;
            case NL80211_STA_INFO_RX_BYTES:
                if (dlen >= 4 && !has_rx64) { uint32_t v; memcpy(&v, data, 4); m->rx_bytes = v; }
                break;
            case NL80211_STA_INFO_TX_BYTES:
                if (dlen >= 4 && !has_tx64) { uint32_t v; memcpy(&v, data, 4); m->tx_bytes = v; }
                break;
            case NL80211_STA_INFO_RX_PACKETS:
                if (dlen >= 4) { uint32_t v; memcpy(&v, data, 4); m->rx_packets = v; }
                break;
            case NL80211_STA_INFO_TX_PACKETS:
                if (dlen >= 4) { uint32_t v; memcpy(&v, data, 4); m->tx_packets = v; }
                break;
            case NL80211_STA_INFO_TX_RETRIES:
                if (dlen >= 4) { uint32_t v; memcpy(&v, data, 4); m->tx_retries = v; }
                break;
            case NL80211_STA_INFO_TX_FAILED:
                if (dlen >= 4) { uint32_t v; memcpy(&v, data, 4); m->tx_failed = v; }
                break;
            case NL80211_STA_INFO_RX_DROP_MISC:
                if (dlen >= 8) memcpy(&m->rx_drop_misc, data, 8);
                break;
            case NL80211_STA_INFO_BEACON_LOSS:
                if (dlen >= 4) { uint32_t v; memcpy(&v, data, 4); m->beacon_loss = v; }
                break;
            case NL80211_STA_INFO_CONNECTED_TIME:
                if (dlen >= 4) memcpy(&m->connected_time_s, data, 4);
                break;
            case NL80211_STA_INFO_INACTIVE_TIME:
                if (dlen >= 4) memcpy(&m->inactive_time_ms, data, 4);
                break;
            case NL80211_STA_INFO_BSS_PARAM:
                parse_bss_param(data, dlen, m);
                break;
            default:
                break;
        }
        int step = NLA_ALIGN(nla->nla_len);
        nla = (struct nlattr *)((char *)nla + step);
        rem -= step;
    }
}

static void cb_get_station(struct nlmsghdr *nlh, void *userdata) {
    WifiMetrics *m = (WifiMetrics *)userdata;
    if (nlh->nlmsg_len < NLMSG_HDRLEN + GENL_HDRLEN) return;
    /* Prendi solo la prima station (l'AP in modalità managed) */
    if (m->connected) return;

    struct nlattr *nla = (struct nlattr *)((char *)NLMSG_DATA(nlh) + GENL_HDRLEN);
    int rem = (int)(nlh->nlmsg_len - NLMSG_HDRLEN - GENL_HDRLEN);
    while (rem >= (int)sizeof(struct nlattr) &&
           nla->nla_len >= sizeof(struct nlattr) &&
           nla->nla_len <= (unsigned int)rem) {
        uint16_t type = nla->nla_type & NLA_TYPE_MASK;
        void *data = (char *)nla + NLA_HDRLEN;
        int dlen = (int)nla->nla_len - NLA_HDRLEN;
        if (type == NL80211_ATTR_MAC && dlen == 6) {
            const uint8_t *b = (const uint8_t *)data;
            snprintf(m->bssid, sizeof(m->bssid),
                     "%02x:%02x:%02x:%02x:%02x:%02x",
                     b[0], b[1], b[2], b[3], b[4], b[5]);
            m->connected = true;
        } else if (type == NL80211_ATTR_STA_INFO) {
            parse_sta_info(data, dlen, m);
            m->connected = true;
        }
        int step = NLA_ALIGN(nla->nla_len);
        nla = (struct nlattr *)((char *)nla + step);
        rem -= step;
    }
}

static void cb_get_survey(struct nlmsghdr *nlh, void *userdata) {
    WifiMetrics *m = (WifiMetrics *)userdata;
    if (nlh->nlmsg_len < NLMSG_HDRLEN + GENL_HDRLEN) return;
    struct nlattr *nla = (struct nlattr *)((char *)NLMSG_DATA(nlh) + GENL_HDRLEN);
    int rem = (int)(nlh->nlmsg_len - NLMSG_HDRLEN - GENL_HDRLEN);
    while (rem >= (int)sizeof(struct nlattr) &&
           nla->nla_len >= sizeof(struct nlattr) &&
           nla->nla_len <= (unsigned int)rem) {
        uint16_t type = nla->nla_type & NLA_TYPE_MASK;
        void *data = (char *)nla + NLA_HDRLEN;
        int dlen = (int)nla->nla_len - NLA_HDRLEN;
        if (type == NL80211_ATTR_SURVEY_INFO) {
            struct nlattr *sn = (struct nlattr *)data;
            int srem = dlen;
            bool in_use = false;
            uint32_t sfreq = 0;
            bool has_noise = false;
            int noise = 0;
            bool has_time = false;
            uint64_t t_act = 0, t_busy = 0, t_rx = 0, t_tx = 0;

            while (srem >= (int)sizeof(struct nlattr) &&
                   sn->nla_len >= sizeof(struct nlattr) &&
                   sn->nla_len <= (unsigned int)srem) {
                uint16_t st = sn->nla_type & NLA_TYPE_MASK;
                void *sd = (char *)sn + NLA_HDRLEN;
                int sdl = (int)sn->nla_len - NLA_HDRLEN;
                switch (st) {
                    case NL80211_SURVEY_INFO_IN_USE:
                        in_use = true;
                        break;
                    case NL80211_SURVEY_INFO_FREQUENCY:
                        if (sdl >= 4) memcpy(&sfreq, sd, 4);
                        break;
                    case NL80211_SURVEY_INFO_NOISE:
                        if (sdl >= 1) { noise = (int)(*(int8_t *)sd); has_noise = true; }
                        break;
                    case NL80211_SURVEY_INFO_TIME:
                        if (sdl >= 8) { memcpy(&t_act, sd, 8); has_time = true; }
                        break;
                    case NL80211_SURVEY_INFO_TIME_BUSY:
                        if (sdl >= 8) memcpy(&t_busy, sd, 8);
                        break;
                    case NL80211_SURVEY_INFO_TIME_RX:
                        if (sdl >= 8) memcpy(&t_rx, sd, 8);
                        break;
                    case NL80211_SURVEY_INFO_TIME_TX:
                        if (sdl >= 8) memcpy(&t_tx, sd, 8);
                        break;
                    default:
                        break;
                }
                int sstep = NLA_ALIGN(sn->nla_len);
                sn = (struct nlattr *)((char *)sn + sstep);
                srem -= sstep;
            }
            if (in_use || (m->freq_mhz > 0 && sfreq == m->freq_mhz)) {
                if (has_noise && noise < 0 && noise > -130) {
                    m->has_noise = true;
                    m->noise_dbm = noise;
                }
                if (has_time) {
                    m->has_survey_time = true;
                    m->survey_active_ms = t_act;
                    m->survey_busy_ms = t_busy;
                    m->survey_rx_ms = t_rx;
                    m->survey_tx_ms = t_tx;
                }
            }
        }
        int step = NLA_ALIGN(nla->nla_len);
        nla = (struct nlattr *)((char *)nla + step);
        rem -= step;
    }
}

/* Fallback per leggere SSID/BSSID/Signal dal BSS associato via GET_SCAN */
static void cb_get_scan_ssid(struct nlmsghdr *nlh, void *userdata) {
    WifiMetrics *m = (WifiMetrics *)userdata;
    if (m->ssid[0] != '\0') return;
    if (nlh->nlmsg_len < NLMSG_HDRLEN + GENL_HDRLEN) return;
    struct nlattr *nla = (struct nlattr *)((char *)NLMSG_DATA(nlh) + GENL_HDRLEN);
    int rem = (int)(nlh->nlmsg_len - NLMSG_HDRLEN - GENL_HDRLEN);
    while (rem >= (int)sizeof(struct nlattr) &&
           nla->nla_len >= sizeof(struct nlattr) &&
           nla->nla_len <= (unsigned int)rem) {
        uint16_t type = nla->nla_type & NLA_TYPE_MASK;
        void *data = (char *)nla + NLA_HDRLEN;
        int dlen = (int)nla->nla_len - NLA_HDRLEN;
        if (type == NL80211_ATTR_BSS) {
            struct nlattr *bn = (struct nlattr *)data;
            int brem = dlen;
            bool associated = false;
            const uint8_t *ies = NULL;
            int ies_len = 0;
            while (brem >= (int)sizeof(struct nlattr) &&
                   bn->nla_len >= sizeof(struct nlattr) &&
                   bn->nla_len <= (unsigned int)brem) {
                uint16_t bt = bn->nla_type & NLA_TYPE_MASK;
                void *bd = (char *)bn + NLA_HDRLEN;
                int bdl = (int)bn->nla_len - NLA_HDRLEN;
                if (bt == NL80211_BSS_STATUS && bdl >= 4) {
                    uint32_t st;
                    memcpy(&st, bd, 4);
                    if (st == NL80211_BSS_STATUS_ASSOCIATED) associated = true;
                } else if (bt == NL80211_BSS_INFORMATION_ELEMENTS && bdl > 2) {
                    ies = (const uint8_t *)bd;
                    ies_len = bdl;
                }
                int bstep = NLA_ALIGN(bn->nla_len);
                bn = (struct nlattr *)((char *)bn + bstep);
                brem -= bstep;
            }
            if (associated && ies) {
                int pos = 0;
                while (pos + 2 <= ies_len) {
                    uint8_t tag = ies[pos];
                    uint8_t tlen = ies[pos + 1];
                    if (pos + 2 + tlen > ies_len) break;
                    if (tag == 0 && tlen > 0) {
                        int cp = tlen < (int)sizeof(m->ssid) - 1 ? tlen : (int)sizeof(m->ssid) - 1;
                        memcpy(m->ssid, ies + pos + 2, (size_t)cp);
                        m->ssid[cp] = '\0';
                        break;
                    }
                    pos += 2 + tlen;
                }
            }
        }
        int step = NLA_ALIGN(nla->nla_len);
        nla = (struct nlattr *)((char *)nla + step);
        rem -= step;
    }
}

/* Fallback /proc/net/wireless se nl80211 non restituisce segnale */
static void read_proc_wireless_fallback(const char *ifname, WifiMetrics *m) {
    FILE *f = fopen("/proc/net/wireless", "r");
    if (!f) return;
    char line[256];
    int lineno = 0;
    while (fgets(line, sizeof(line), f)) {
        lineno++;
        if (lineno <= 2) continue;
        char *colon = strchr(line, ':');
        if (!colon) continue;
        *colon = '\0';
        char *name = line;
        while (*name && isspace((unsigned char)*name)) name++;
        if (strcmp(name, ifname) != 0) continue;

        int status = 0;
        double link = 0, level = 0, noise = 0;
        if (sscanf(colon + 1, "%d %lf %lf %lf", &status, &link, &level, &noise) >= 3) {
            if (!m->has_signal && level != 0) {
                m->signal_dbm = (level > 0) ? (int)(level - 256.0) : (int)level;
                m->has_signal = true;
                m->connected = true;
            }
            if (!m->has_noise && noise < 0 && noise > -130) {
                m->noise_dbm = (int)noise;
                m->has_noise = true;
            }
        }
        break;
    }
    fclose(f);
}

typedef NlContext PlatformCtx;

static void platform_init(PlatformCtx *ctx) {
    if (!nl_init(ctx)) ctx->sock = -1;
}

static void platform_close(PlatformCtx *ctx) {
    nl_close(ctx);
}

static void platform_poll_raw(PlatformCtx *nl, const char *ifname, WifiMetrics *m) {
    m->ifindex = if_nametoindex(ifname);
    read_iface_driver(ifname, m->driver, sizeof(m->driver));
    read_iface_ipv4(ifname, m->ipv4, sizeof(m->ipv4));
    read_iface_gateway(ifname, m->gateway, sizeof(m->gateway));

    if (nl->sock >= 0 && m->ifindex > 0) {
        uint8_t req[256];
        struct nlmsghdr *nlh;
        struct genlmsghdr *genl;
        uint32_t ifidx = m->ifindex;

        /* 1. GET_INTERFACE */
        memset(req, 0, sizeof(req));
        nlh = (struct nlmsghdr *)req;
        nlh->nlmsg_len = NLMSG_HDRLEN + GENL_HDRLEN;
        nlh->nlmsg_type = nl->family_id;
        nlh->nlmsg_flags = NLM_F_REQUEST;
        genl = (struct genlmsghdr *)NLMSG_DATA(nlh);
        genl->cmd = NL80211_CMD_GET_INTERFACE;
        genl->version = 1;
        nl_put_attr(nlh, NL80211_ATTR_IFINDEX, &ifidx, sizeof(ifidx));
        (void)nl_send_and_recv(nl, nlh, false, cb_get_interface, m);

        /* 2. GET_STATION (DUMP) */
        memset(req, 0, sizeof(req));
        nlh = (struct nlmsghdr *)req;
        nlh->nlmsg_len = NLMSG_HDRLEN + GENL_HDRLEN;
        nlh->nlmsg_type = nl->family_id;
        nlh->nlmsg_flags = NLM_F_REQUEST | NLM_F_DUMP;
        genl = (struct genlmsghdr *)NLMSG_DATA(nlh);
        genl->cmd = NL80211_CMD_GET_STATION;
        genl->version = 1;
        nl_put_attr(nlh, NL80211_ATTR_IFINDEX, &ifidx, sizeof(ifidx));
        (void)nl_send_and_recv(nl, nlh, true, cb_get_station, m);

        /* 3. GET_SURVEY (DUMP) */
        memset(req, 0, sizeof(req));
        nlh = (struct nlmsghdr *)req;
        nlh->nlmsg_len = NLMSG_HDRLEN + GENL_HDRLEN;
        nlh->nlmsg_type = nl->family_id;
        nlh->nlmsg_flags = NLM_F_REQUEST | NLM_F_DUMP;
        genl = (struct genlmsghdr *)NLMSG_DATA(nlh);
        genl->cmd = NL80211_CMD_GET_SURVEY;
        genl->version = 1;
        nl_put_attr(nlh, NL80211_ATTR_IFINDEX, &ifidx, sizeof(ifidx));
        (void)nl_send_and_recv(nl, nlh, true, cb_get_survey, m);

        /* 4. Se SSID manca ma siamo connessi, prova GET_SCAN */
        if (m->connected && m->ssid[0] == '\0') {
            memset(req, 0, sizeof(req));
            nlh = (struct nlmsghdr *)req;
            nlh->nlmsg_len = NLMSG_HDRLEN + GENL_HDRLEN;
            nlh->nlmsg_type = nl->family_id;
            nlh->nlmsg_flags = NLM_F_REQUEST | NLM_F_DUMP;
            genl = (struct genlmsghdr *)NLMSG_DATA(nlh);
            genl->cmd = NL80211_CMD_GET_SCAN;
            genl->version = 1;
            nl_put_attr(nlh, NL80211_ATTR_IFINDEX, &ifidx, sizeof(ifidx));
            (void)nl_send_and_recv(nl, nlh, true, cb_get_scan_ssid, m);
        }
    }

    if (!m->has_signal) {
        read_proc_wireless_fallback(ifname, m);
    }
}

#elif defined(_WIN32)

typedef struct {
    HANDLE hClient;
    int num_guids;
    GUID guids[MAX_IFACES];
    char names[MAX_IFACES][WM_IFNAME_LEN];
    char descs[MAX_IFACES][64];
} PlatformCtx;

static void win_guid_to_str(const GUID *g, char *buf, size_t sz) {
    snprintf(buf, sz, "{%08lX-%04X-%04X-%02X%02X-%02X%02X%02X%02X%02X%02X}",
             (unsigned long)g->Data1, (unsigned int)g->Data2, (unsigned int)g->Data3,
             g->Data4[0], g->Data4[1], g->Data4[2], g->Data4[3],
             g->Data4[4], g->Data4[5], g->Data4[6], g->Data4[7]);
}

static void win_fill_iphlpapi(const GUID *guid, WifiMetrics *m, char *friendly_out, size_t friendly_sz, bool *if_up_out) {
    char target_guid[64];
    win_guid_to_str(guid, target_guid, sizeof(target_guid));
    if (if_up_out) *if_up_out = false;

    ULONG buf_len = 32768;
    PIP_ADAPTER_ADDRESSES addrs = (PIP_ADAPTER_ADDRESSES)malloc(buf_len);
    if (!addrs) return;

    ULONG flags = GAA_FLAG_INCLUDE_GATEWAYS | GAA_FLAG_SKIP_ANYCAST | GAA_FLAG_SKIP_MULTICAST;
    ULONG ret = GetAdaptersAddresses(AF_INET, flags, NULL, addrs, &buf_len);
    if (ret == ERROR_BUFFER_OVERFLOW) {
        PIP_ADAPTER_ADDRESSES resized = (PIP_ADAPTER_ADDRESSES)realloc(addrs, buf_len);
        if (!resized) { free(addrs); return; }
        addrs = resized;
        ret = GetAdaptersAddresses(AF_INET, flags, NULL, addrs, &buf_len);
    }
    if (ret != NO_ERROR) {
        free(addrs);
        return;
    }

    for (PIP_ADAPTER_ADDRESSES aa = addrs; aa != NULL; aa = aa->Next) {
        if (!aa->AdapterName) continue;
        if (_stricmp(aa->AdapterName, target_guid) != 0) continue;

        if (friendly_out && friendly_sz > 0 && aa->FriendlyName) {
            WideCharToMultiByte(CP_UTF8, 0, aa->FriendlyName, -1, friendly_out, (int)friendly_sz, NULL, NULL);
        }
        if (m) {
            if (aa->PhysicalAddressLength == 6) {
                const uint8_t *b = aa->PhysicalAddress;
                snprintf(m->mac_str, sizeof(m->mac_str), "%02x:%02x:%02x:%02x:%02x:%02x",
                         b[0], b[1], b[2], b[3], b[4], b[5]);
            }
            for (PIP_ADAPTER_UNICAST_ADDRESS ua = aa->FirstUnicastAddress; ua != NULL; ua = ua->Next) {
                if (ua->Address.lpSockaddr && ua->Address.lpSockaddr->sa_family == AF_INET) {
                    struct sockaddr_in *sin = (struct sockaddr_in *)ua->Address.lpSockaddr;
                    inet_ntop(AF_INET, &sin->sin_addr, m->ipv4, (socklen_t)sizeof(m->ipv4));
                    break;
                }
            }
            for (PIP_ADAPTER_GATEWAY_ADDRESS_LH gw = aa->FirstGatewayAddress; gw != NULL; gw = gw->Next) {
                if (gw->Address.lpSockaddr && gw->Address.lpSockaddr->sa_family == AF_INET) {
                    struct sockaddr_in *sin = (struct sockaddr_in *)gw->Address.lpSockaddr;
                    inet_ntop(AF_INET, &sin->sin_addr, m->gateway, (socklen_t)sizeof(m->gateway));
                    break;
                }
            }
            MIB_IF_ROW2 row;
            memset(&row, 0, sizeof(row));
            row.InterfaceLuid = aa->Luid;
            if (GetIfEntry2(&row) == NO_ERROR) {
                bool is_up = (row.OperStatus == IfOperStatusUp);
                if (if_up_out) *if_up_out = is_up;
                m->rx_bytes = row.InOctets;
                m->tx_bytes = row.OutOctets;
                m->rx_packets = row.InUcastPkts + row.InNUcastPkts;
                m->tx_packets = row.OutUcastPkts + row.OutNUcastPkts;
                m->rx_drop_misc = row.InDiscards + row.InErrors;
                m->tx_failed = row.OutErrors + row.OutDiscards;
                if (is_up) {
                    if (row.TransmitLinkSpeed > 0 && row.TransmitLinkSpeed != (ULONG64)-1) {
                        m->tx_rate.valid = true;
                        m->tx_rate.mbps = (double)row.TransmitLinkSpeed / 1e6;
                    }
                    if (row.ReceiveLinkSpeed > 0 && row.ReceiveLinkSpeed != (ULONG64)-1) {
                        m->rx_rate.valid = true;
                        m->rx_rate.mbps = (double)row.ReceiveLinkSpeed / 1e6;
                    }
                }
            }
        }
        break;
    }
    free(addrs);
}

static PlatformCtx g_win_ctx_cache;

static void platform_init(PlatformCtx *ctx) {
    memset(ctx, 0, sizeof(*ctx));
    DWORD ver = 0;
    if (WlanOpenHandle(2, NULL, &ver, &ctx->hClient) != ERROR_SUCCESS) {
        ctx->hClient = NULL;
    }
}

static void platform_close(PlatformCtx *ctx) {
    if (ctx->hClient) {
        WlanCloseHandle(ctx->hClient, NULL);
        ctx->hClient = NULL;
    }
}

static int discover_wifi_interfaces(char ifaces[MAX_IFACES][WM_IFNAME_LEN]) {
    memset(&g_win_ctx_cache, 0, sizeof(g_win_ctx_cache));
    HANDLE hClient = NULL;
    DWORD ver = 0;
    if (WlanOpenHandle(2, NULL, &ver, &hClient) != ERROR_SUCCESS) return 0;

    PWLAN_INTERFACE_INFO_LIST pList = NULL;
    int count = 0;
    if (WlanEnumInterfaces(hClient, NULL, &pList) == ERROR_SUCCESS && pList) {
        /* Two passes: connected adapters first so auto-detect picks active Wi-Fi */
        for (int pass = 0; pass < 2; pass++) {
            for (DWORD i = 0; i < pList->dwNumberOfItems && count < MAX_IFACES; i++) {
                const WLAN_INTERFACE_INFO *info = &pList->InterfaceInfo[i];
                bool is_conn = (info->isState == wlan_interface_state_connected);
                if ((pass == 0 && !is_conn) || (pass == 1 && is_conn)) continue;

                g_win_ctx_cache.guids[count] = info->InterfaceGuid;

                char desc[64] = {0};
                WideCharToMultiByte(CP_UTF8, 0, info->strInterfaceDescription, -1,
                                    desc, (int)sizeof(desc), NULL, NULL);
                snprintf(g_win_ctx_cache.descs[count], sizeof(g_win_ctx_cache.descs[count]), "%s", desc);

                char friendly[WM_IFNAME_LEN] = {0};
                win_fill_iphlpapi(&info->InterfaceGuid, NULL, friendly, sizeof(friendly), NULL);
                if (friendly[0] != '\0') {
                    snprintf(ifaces[count], WM_IFNAME_LEN, "%s", friendly);
                } else if (desc[0] != '\0') {
                    snprintf(ifaces[count], WM_IFNAME_LEN, "%.*s", WM_IFNAME_LEN - 1, desc);
                } else {
                    snprintf(ifaces[count], WM_IFNAME_LEN, "Wi-Fi %d", count + 1);
                }
                memcpy(g_win_ctx_cache.names[count], ifaces[count], WM_IFNAME_LEN);
                g_win_ctx_cache.names[count][WM_IFNAME_LEN - 1] = '\0';
                count++;
            }
        }
        WlanFreeMemory(pList);
    }
    WlanCloseHandle(hClient, NULL);
    g_win_ctx_cache.num_guids = count;
    return count;
}

static void win_set_phy_flags(RateInfo *r, int phy) {
    /* DOT11_PHY_TYPE (windot11.h): 4..6=a/b/g, 7=HT(Wi-Fi 4), 8=VHT(Wi-Fi 5),
     * 9=DMG(11ad), 10=HE(Wi-Fi 6/6E), 11=EHT(Wi-Fi 7) */
    if (phy == 11) { r->is_eht = true; r->has_phy = true; }
    else if (phy == 10) { r->is_he = true; r->has_phy = true; }
    else if (phy == 8) { r->is_vht = true; r->has_phy = true; }
    else if (phy == 7) { r->is_ht = true; r->has_phy = true; }
    else if (phy >= 4 && phy <= 6) { r->has_phy = true; }
}

static void platform_poll_raw(PlatformCtx *ctx, const char *ifname, WifiMetrics *m) {
    snprintf(m->driver, sizeof(m->driver), "Windows WLAN");
    snprintf(m->ipv4, sizeof(m->ipv4), "N/A");
    snprintf(m->gateway, sizeof(m->gateway), "N/A");

    if (!ctx->hClient || g_win_ctx_cache.num_guids == 0) return;

    int idx = 0;
    for (int i = 0; i < g_win_ctx_cache.num_guids; i++) {
        if (strcmp(g_win_ctx_cache.names[i], ifname) == 0) {
            idx = i;
            break;
        }
    }
    const GUID *guid = &g_win_ctx_cache.guids[idx];
    if (g_win_ctx_cache.descs[idx][0] != '\0') {
        snprintf(m->driver, sizeof(m->driver), "%.28s", g_win_ctx_cache.descs[idx]);
    }
    bool if_up = false;
    win_fill_iphlpapi(guid, m, NULL, 0, &if_up);

    /* 1. Query interface connection state independently: succeeds on Windows 11 24H2+
     *    even without Location Services permission or Administrator elevation. */
    WLAN_INTERFACE_STATE *pState = NULL;
    DWORD state_sz = 0;
    WLAN_OPCODE_VALUE_TYPE op_type = wlan_opcode_value_type_invalid;
    if (WlanQueryInterface(ctx->hClient, guid, wlan_intf_opcode_interface_state,
                           NULL, &state_sz, (PVOID *)&pState, &op_type) == ERROR_SUCCESS && pState) {
        if (*pState == wlan_interface_state_connected) {
            m->connected = true;
        }
        WlanFreeMemory(pState);
    } else if (if_up) {
        m->connected = true;
    }

    /* 2. Query full connection attributes (SSID, BSSID, PHY, TX/RX rate).
     *    On Windows 11 24H2+, returns ERROR_ACCESS_DENIED (5) unless Location
     *    Services are enabled or running elevated. */
    DWORD data_size = 0;
    PWLAN_CONNECTION_ATTRIBUTES conn = NULL;
    DWORD conn_err = WlanQueryInterface(ctx->hClient, guid, wlan_intf_opcode_current_connection,
                                        NULL, &data_size, (PVOID *)&conn, &op_type);
    ULONG fallback_quality = 0;
    bool has_fallback_quality = false;

    if (conn_err == ERROR_SUCCESS && conn) {
        if (conn->isState == wlan_interface_state_connected) {
            m->connected = true;
            const WLAN_ASSOCIATION_ATTRIBUTES *aa = &conn->wlanAssociationAttributes;

            ULONG slen = aa->dot11Ssid.uSSIDLength;
            if (slen >= sizeof(m->ssid)) slen = (ULONG)(sizeof(m->ssid) - 1);
            memcpy(m->ssid, aa->dot11Ssid.ucSSID, slen);
            m->ssid[slen] = '\0';

            const uint8_t *b = aa->dot11Bssid;
            snprintf(m->bssid, sizeof(m->bssid), "%02x:%02x:%02x:%02x:%02x:%02x",
                     b[0], b[1], b[2], b[3], b[4], b[5]);

            int phy = (int)aa->dot11PhyType;
            if (aa->ulTxRate > 0) {
                m->tx_rate.valid = true;
                m->tx_rate.mbps = (double)aa->ulTxRate / 1000.0;
                win_set_phy_flags(&m->tx_rate, phy);
            }
            if (aa->ulRxRate > 0) {
                m->rx_rate.valid = true;
                m->rx_rate.mbps = (double)aa->ulRxRate / 1000.0;
                win_set_phy_flags(&m->rx_rate, phy);
            }
            fallback_quality = aa->wlanSignalQuality;
            has_fallback_quality = true;

            /* Lookup matching BSSID in BSS list for exact center frequency & beacon period */
            PWLAN_BSS_LIST bss_list = NULL;
            if (WlanGetNetworkBssList(ctx->hClient, guid, (PDOT11_SSID)&aa->dot11Ssid,
                                      aa->dot11BssType, conn->wlanSecurityAttributes.bSecurityEnabled,
                                      NULL, &bss_list) == ERROR_SUCCESS && bss_list) {
                for (DWORD k = 0; k < bss_list->dwNumberOfItems; k++) {
                    const WLAN_BSS_ENTRY *be = &bss_list->wlanBssEntries[k];
                    if (memcmp(be->dot11Bssid, aa->dot11Bssid, 6) == 0) {
                        if (be->ulChCenterFrequency > 1000000) {
                            m->freq_mhz = (uint32_t)(be->ulChCenterFrequency / 1000);
                            if (m->channel == 0) m->channel = freq_to_channel(m->freq_mhz);
                        }
                        if (!m->has_signal && be->lRssi < 0) {
                            m->signal_dbm = (int)be->lRssi;
                            m->has_signal = true;
                        }
                        if (be->usBeaconPeriod > 0) {
                            m->beacon_interval = be->usBeaconPeriod;
                            m->dtim_period = 1;
                            m->has_bss_param = true;
                        }
                        break;
                    }
                }
                WlanFreeMemory(bss_list);
            }
        } else {
            m->connected = false;
        }
        WlanFreeMemory(conn);
    } else if (conn_err == ERROR_ACCESS_DENIED && m->connected) {
        m->ssid_restricted = true;
    }

    /* 3. Query exact RSSI (dBm) and channel independently — both succeed on Win11 24H2+
     *    even when wlan_intf_opcode_current_connection is restricted by Location privacy. */
    if (m->connected) {
        LONG *pRssi = NULL;
        DWORD rssi_sz = 0;
        if (WlanQueryInterface(ctx->hClient, guid, wlan_intf_opcode_rssi,
                               NULL, &rssi_sz, (PVOID *)&pRssi, &op_type) == ERROR_SUCCESS && pRssi) {
            if (*pRssi < 0 && *pRssi > -128) {
                m->signal_dbm = (int)(*pRssi);
                m->has_signal = true;
            }
            WlanFreeMemory(pRssi);
        }
        if (!m->has_signal && has_fallback_quality) {
            m->signal_dbm = -100 + (int)(fallback_quality / 2);
            m->has_signal = true;
        }

        ULONG *pCh = NULL;
        DWORD ch_sz = 0;
        if (WlanQueryInterface(ctx->hClient, guid, wlan_intf_opcode_channel_number,
                               NULL, &ch_sz, (PVOID *)&pCh, &op_type) == ERROR_SUCCESS && pCh) {
            m->channel = (int)(*pCh);
            WlanFreeMemory(pCh);
        }

        if (m->freq_mhz == 0 && m->channel > 0) {
            if (m->channel <= 14) m->freq_mhz = (m->channel == 14) ? 2484U : (uint32_t)(2407 + m->channel * 5);
            else m->freq_mhz = (uint32_t)(5000 + m->channel * 5);
        }
    } else {
        m->tx_rate.valid = false;
        m->rx_rate.valid = false;
    }
}

#elif defined(__APPLE__)

typedef struct { int unused; } PlatformCtx;

static void platform_init(PlatformCtx *ctx) { (void)ctx; }
static void platform_close(PlatformCtx *ctx) { (void)ctx; }

static int discover_wifi_interfaces(char ifaces[MAX_IFACES][WM_IFNAME_LEN]) {
    return macos_discover_wifi_interfaces(ifaces);
}

static void platform_poll_raw(PlatformCtx *ctx, const char *ifname, WifiMetrics *m) {
    (void)ctx;
    macos_poll_wifi_metrics(ifname, m);
}

#else
#error "Unsupported operating system: WiFiMeter supports Linux, Windows, and macOS."
#endif

static void poll_wifi_metrics(PlatformCtx *ctx, const char *ifname, WifiMetrics *m, AppStats *st) {
    memset(m, 0, sizeof(*m));
    snprintf(m->ifname, sizeof(m->ifname), "%s", ifname);
    snprintf(m->bssid, sizeof(m->bssid), "N/A");
    snprintf(m->mac_str, sizeof(m->mac_str), "N/A");

    platform_poll_raw(ctx, ifname, m);

    if (m->ssid[0] == '\0') {
        if (m->ssid_restricted) {
            snprintf(m->ssid, sizeof(m->ssid), "(Restricted)");
        } else {
            snprintf(m->ssid, sizeof(m->ssid), m->connected ? "(Nascosto)" : "(Disconnesso)");
        }
    }

    /* Calcola retry cumulativo e delta live */
    if (m->tx_packets > 0) {
        m->total_retry_pct = (double)m->tx_retries * 100.0 / (double)m->tx_packets;
    }

    double ts = now_monotonic();
    if (st->has_prev && ts > st->prev_ts && m->connected) {
        double dt = ts - st->prev_ts;
        if (m->rx_bytes >= st->prev_rx_bytes) {
            m->rx_bps = (double)(m->rx_bytes - st->prev_rx_bytes) * 8.0 / dt;
        }
        if (m->tx_bytes >= st->prev_tx_bytes) {
            m->tx_bps = (double)(m->tx_bytes - st->prev_tx_bytes) * 8.0 / dt;
        }
        if (m->tx_packets > st->prev_tx_packets && m->tx_retries >= st->prev_tx_retries) {
            uint64_t dpkt = m->tx_packets - st->prev_tx_packets;
            uint64_t dret = m->tx_retries - st->prev_tx_retries;
            m->live_retry_pct = (double)dret * 100.0 / (double)dpkt;
            if (m->live_retry_pct > 100.0) m->live_retry_pct = 100.0;
        }
        if (m->has_survey_time &&
            m->survey_active_ms > st->prev_survey_active &&
            m->survey_busy_ms >= st->prev_survey_busy) {
            uint64_t da = m->survey_active_ms - st->prev_survey_active;
            uint64_t db = m->survey_busy_ms - st->prev_survey_busy;
            if (db > 0 || st->prev_survey_busy > 0) {
                m->channel_busy_pct = (double)db * 100.0 / (double)da;
                if (m->channel_busy_pct > 100.0) m->channel_busy_pct = 100.0;
                m->has_channel_busy_pct = true;
            }
        }
    }

    st->has_prev = true;
    st->prev_ts = ts;
    st->prev_rx_bytes = m->rx_bytes;
    st->prev_tx_bytes = m->tx_bytes;
    st->prev_tx_packets = m->tx_packets;
    st->prev_tx_retries = m->tx_retries;
    st->prev_survey_active = m->survey_active_ms;
    st->prev_survey_busy = m->survey_busy_ms;
}

/* ============================================================================
 * Gestione Statistiche, Storico, Bookmark & CSV
 * ========================================================================== */

static void stats_reset(AppStats *st) {
    st->hist_head = 0;
    st->hist_count = 0;
    memset(st->history, 0, sizeof(st->history));
    memset(st->history_valid, 0, sizeof(st->history_valid));
    st->has_stats = false;
    st->min_dbm = 0;
    st->max_dbm = -120;
    st->ema_dbm = 0.0;
    st->sample_count = 0;
    st->welford_mean = 0.0;
    st->welford_m2 = 0.0;
}

static double stats_jitter(const AppStats *st) {
    if (st->sample_count < 2) return 0.0;
    return sqrt(st->welford_m2 / (double)(st->sample_count - 1));
}

static bool stats_push_sample(AppStats *st, const WifiMetrics *m) {
    bool new_peak = false;
    st->history[st->hist_head] = m->has_signal ? m->signal_dbm : GRAPH_MIN_DBM;
    st->history_valid[st->hist_head] = m->connected && m->has_signal;
    st->hist_head = (st->hist_head + 1) % HISTORY_LEN;
    if (st->hist_count < HISTORY_LEN) st->hist_count++;

    if (m->connected && m->has_signal) {
        int s = m->signal_dbm;
        if (!st->has_stats) {
            st->has_stats = true;
            st->min_dbm = s;
            st->max_dbm = s;
            st->ema_dbm = (double)s;
            st->sample_count = 1;
            st->welford_mean = (double)s;
            st->welford_m2 = 0.0;
        } else {
            if (s < st->min_dbm) st->min_dbm = s;
            if (s > st->max_dbm) {
                st->max_dbm = s;
                new_peak = true;
            }
            /* EMA leggera per lettura fluida */
            st->ema_dbm = 0.25 * (double)s + 0.75 * st->ema_dbm;
            st->sample_count++;
            double delta = (double)s - st->welford_mean;
            st->welford_mean += delta / (double)st->sample_count;
            double delta2 = (double)s - st->welford_mean;
            st->welford_m2 += delta * delta2;
        }
    }
    return new_peak;
}

static void stats_set_msg(AppStats *st, const char *msg) {
    snprintf(st->status_msg, sizeof(st->status_msg), "%s", msg);
    st->status_msg_until = now_monotonic() + 4.0;
}

static void add_bookmark(AppStats *st, const WifiMetrics *m, UiLang lang) {
    const UiStrings *tr = &STR[lang];
    if (!m->connected || !m->has_signal) {
        stats_set_msg(st, tr->msg_bm_no_conn);
        return;
    }
    if (st->num_bookmarks >= MAX_BOOKMARKS) {
        memmove(&st->bookmarks[0], &st->bookmarks[1],
                (MAX_BOOKMARKS - 1) * sizeof(PositionBookmark));
        st->num_bookmarks = MAX_BOOKMARKS - 1;
    }
    PositionBookmark *bm = &st->bookmarks[st->num_bookmarks++];
    bm->id = ++st->next_bookmark_id;
    format_wall_time(bm->timestamp, sizeof(bm->timestamp));
    bm->rssi_dbm = m->signal_dbm;
    bm->avg_dbm = st->has_stats ? st->ema_dbm : (double)m->signal_dbm;
    bm->peak_dbm = st->has_stats ? st->max_dbm : m->signal_dbm;
    bm->jitter_db = stats_jitter(st);
    int noise = m->has_noise ? m->noise_dbm : DEFAULT_NOISE_DBM;
    bm->snr_db = m->signal_dbm - noise;
    bm->tx_mbps = m->tx_rate.valid ? m->tx_rate.mbps : 0.0;
    bm->rx_mbps = m->rx_rate.valid ? m->rx_rate.mbps : 0.0;
    bm->retry_pct = m->live_retry_pct;
    bm->chain_delta = 0;
    if (m->num_chains >= 2) {
        int cmin = m->chain_signal[0], cmax = m->chain_signal[0];
        for (int i = 1; i < m->num_chains; i++) {
            if (m->chain_signal[i] < cmin) cmin = m->chain_signal[i];
            if (m->chain_signal[i] > cmax) cmax = m->chain_signal[i];
        }
        bm->chain_delta = cmax - cmin;
    }
    snprintf(bm->ssid, sizeof(bm->ssid), "%s", m->ssid);
    bm->channel = m->channel;

    char msg[96];
    snprintf(msg, sizeof(msg), tr->msg_bm_saved_fmt, bm->id, bm->rssi_dbm, bm->avg_dbm);
    stats_set_msg(st, msg);
}

static void export_bookmarks_csv(AppStats *st, const WifiMetrics *m, UiLang lang) {
    const UiStrings *tr = &STR[lang];
    const char *fname = tr->csv_filename;
    FILE *f = fopen(fname, "w");
    if (!f) {
        char err[96];
        snprintf(err, sizeof(err), tr->msg_csv_err_fmt, fname);
        stats_set_msg(st, err);
        return;
    }
    fputs(tr->csv_header, f);
    if (st->num_bookmarks == 0 && m->connected && m->has_signal) {
        char ts[16];
        format_wall_time(ts, sizeof(ts));
        int noise = m->has_noise ? m->noise_dbm : DEFAULT_NOISE_DBM;
        fprintf(f, "1,%s,\"%s\",%d,%d,%.1f,%d,%.2f,%d,%.1f,%.1f,%.1f,0\n",
                ts, m->ssid, m->channel, m->signal_dbm,
                st->has_stats ? st->ema_dbm : (double)m->signal_dbm,
                st->has_stats ? st->max_dbm : m->signal_dbm,
                stats_jitter(st), m->signal_dbm - noise,
                m->tx_rate.mbps, m->rx_rate.mbps, m->live_retry_pct);
    } else {
        for (int i = 0; i < st->num_bookmarks; i++) {
            const PositionBookmark *b = &st->bookmarks[i];
            fprintf(f, "%d,%s,\"%s\",%d,%d,%.1f,%d,%.2f,%d,%.1f,%.1f,%.1f,%d\n",
                    b->id, b->timestamp, b->ssid, b->channel, b->rssi_dbm,
                    b->avg_dbm, b->peak_dbm, b->jitter_db, b->snr_db,
                    b->tx_mbps, b->rx_mbps, b->retry_pct, b->chain_delta);
        }
    }
    fclose(f);
    char ok[96];
    snprintf(ok, sizeof(ok), tr->msg_csv_ok_fmt, fname);
    stats_set_msg(st, ok);
}

/* ============================================================================
 * Componenti Grafici TUI — Icona Wi-Fi a 5 tacche ad archi (8 righe x 25 col)
 * ========================================================================== */

static void format_wifi_icon_row(int row, int bars, const char *active_col, char *out, size_t sz) {
    /*
     * Ogni riga appartiene a una tacca (5 = arco più esterno, 1 = punto centrale):
     *   row 0,1 -> tacca 5
     *   row 2,3 -> tacca 4
     *   row 4,5 -> tacca 3
     *   row 6   -> tacca 2
     *   row 7   -> tacca 1
     */
    static const char *art[8] = {
        "      ▄▄▄█████████▄▄▄      ",
        "   ▄██▀▀           ▀▀██▄   ",
        "        ▄▄███████▄▄        ",
        "      ▄█▀         ▀█▄      ",
        "          ▄▄███▄▄          ",
        "        ▄▀       ▀▄        ",
        "          ▄▀▀▀▀▀▄          ",
        "            ▄█▄            "
    };
    static const int tier_for_row[8] = { 5, 5, 4, 4, 3, 3, 2, 1 };

    if (row < 0 || row >= 8) {
        snprintf(out, sz, "%27s", "");
        return;
    }
    int tier = tier_for_row[row];
    bool lit = (bars >= tier);
    const char *col = lit ? active_col : C_DARKGRAY;
    snprintf(out, sz, "%s%s%s", col, art[row], C_RESET);
}

/* Costruisce barra orizzontale sub-carattere con marcatore picco e baseline */
static void format_signal_bar(int dbm, bool has_peak, int peak_dbm,
                              bool has_base, double base_dbm,
                              int width, char *out, size_t sz) {
    static const char *partials[8] = { " ", "▏", "▎", "▍", "▌", "▋", "▊", "▉" };
    StrBuf sb;
    sb_init(&sb, 1024);

    double norm = (double)(dbm - GRAPH_MIN_DBM) / (double)(GRAPH_MAX_DBM - GRAPH_MIN_DBM);
    if (norm < 0.0) norm = 0.0;
    if (norm > 1.0) norm = 1.0;

    double fill_cols = norm * (double)width;
    int full = (int)fill_cols;
    int frac = (int)lround((fill_cols - (double)full) * 8.0);
    if (frac >= 8) { full++; frac = 0; }

    int peak_col = -1;
    if (has_peak) {
        double pn = (double)(peak_dbm - GRAPH_MIN_DBM) / (double)(GRAPH_MAX_DBM - GRAPH_MIN_DBM);
        if (pn < 0.0) pn = 0.0;
        if (pn > 1.0) pn = 1.0;
        peak_col = (int)lround(pn * (double)(width - 1));
    }

    int base_col = -1;
    if (has_base) {
        double bn = (base_dbm - (double)GRAPH_MIN_DBM) / (double)(GRAPH_MAX_DBM - GRAPH_MIN_DBM);
        if (bn < 0.0) bn = 0.0;
        if (bn > 1.0) bn = 1.0;
        base_col = (int)lround(bn * (double)(width - 1));
    }

    const char *last_col = NULL;
    for (int i = 0; i < width; i++) {
        int col_dbm = GRAPH_MIN_DBM + (i * (GRAPH_MAX_DBM - GRAPH_MIN_DBM)) / (width > 1 ? width - 1 : 1);
        const char *c = dbm_to_color(col_dbm);
        const char *use_col = NULL;
        const char *glyph = NULL;

        if (i == base_col && i >= full) {
            use_col = C_MAGENTA;
            glyph = "│";
        } else if (i == peak_col && i >= full) {
            use_col = C_WHITE;
            glyph = "┃";
        } else if (i < full) {
            use_col = c;
            glyph = "█";
        } else if (i == full && frac > 0) {
            use_col = c;
            glyph = partials[frac];
        } else {
            use_col = C_DARKGRAY;
            glyph = "░";
        }

        if (use_col != last_col) {
            sb_append(&sb, use_col);
            last_col = use_col;
        }
        sb_append(&sb, glyph);
    }
    sb_append(&sb, C_RESET);

    snprintf(out, sz, "%s", sb.data ? sb.data : "");
    sb_free(&sb);
}

static void draw_box_top(StrBuf *sb, int inner_w, const char *title) {
    sb_append(sb, C_BORDER "╭─" C_RESET);
    if (title && title[0]) {
        sb_printf(sb, " %s%s%s%s ", C_BOLD, C_CYAN, title, C_RESET);
        int used = 1 + 1 + utf8_visual_width(title) + 1;
        sb_append(sb, C_BORDER);
        sb_repeat(sb, "─", inner_w - used > 0 ? inner_w - used : 0);
        sb_append(sb, "╮" C_RESET "\n");
    } else {
        sb_append(sb, C_BORDER);
        sb_repeat(sb, "─", inner_w - 1);
        sb_append(sb, "╮" C_RESET "\n");
    }
}

static void draw_box_mid(StrBuf *sb, int inner_w, const char *title) {
    sb_append(sb, C_BORDER "├─" C_RESET);
    if (title && title[0]) {
        sb_printf(sb, " %s%s%s%s ", C_BOLD, C_CYAN, title, C_RESET);
        int used = 1 + 1 + utf8_visual_width(title) + 1;
        sb_append(sb, C_BORDER);
        sb_repeat(sb, "─", inner_w - used > 0 ? inner_w - used : 0);
        sb_append(sb, "┤" C_RESET "\n");
    } else {
        sb_append(sb, C_BORDER);
        sb_repeat(sb, "─", inner_w - 1);
        sb_append(sb, "┤" C_RESET "\n");
    }
}

static void draw_box_bot(StrBuf *sb, int inner_w) {
    sb_append(sb, C_BORDER "╰");
    sb_repeat(sb, "─", inner_w);
    sb_append(sb, "╯" C_RESET "\n");
}

static void draw_box_row(StrBuf *sb, int inner_w, const char *content) {
    sb_append(sb, C_BORDER "│" C_RESET " ");
    sb_append_cell(sb, content, inner_w - 2);
    sb_append(sb, " " C_BORDER "│" C_RESET "\n");
}

static void draw_box_split_row(StrBuf *sb, int left_w, int right_w,
                               const char *left, const char *right) {
    sb_append(sb, C_BORDER "│" C_RESET " ");
    sb_append_cell(sb, left, left_w - 2);
    sb_append(sb, " " C_BORDER "│" C_RESET " ");
    sb_append_cell(sb, right, right_w - 2);
    sb_append(sb, " " C_BORDER "│" C_RESET "\n");
}

/* ============================================================================
 * Rendering Completo della Dashboard
 * ========================================================================== */

static void render_dashboard(StrBuf *sb, const WifiMetrics *m, const AppStats *st,
                             int term_cols, int term_rows, int interval_ms,
                             bool paused, bool beep_on, bool once_mode, UiLang lang) {
    const UiStrings *tr = &STR[lang];
    sb_reset(sb);
    if (!once_mode) {
        sb_append(sb, "\x1b[H");
    }

    int box_w = term_cols;
    if (box_w > 116) box_w = 116;
    if (box_w < 78) box_w = 78;
    int inner_w = box_w - 2;

    char now_str[16];
    format_wall_time(now_str, sizeof(now_str));

    int rssi = m->has_signal ? m->signal_dbm : GRAPH_MIN_DBM;
    int bars = (m->connected && m->has_signal) ? dbm_to_bars(rssi) : 0;
    int qual = (m->connected && m->has_signal) ? dbm_to_quality(rssi) : 0;
    int noise = m->has_noise ? m->noise_dbm : DEFAULT_NOISE_DBM;
    int snr = (m->connected && m->has_signal) ? (rssi - noise) : 0;
    const char *sig_col = (m->connected && m->has_signal) ? dbm_to_color(rssi) : C_RED;
    const char *sig_lbl = (m->connected && m->has_signal) ? dbm_to_label(rssi, lang) : tr->grade_disc;
    double jitter = stats_jitter(st);

    /* ------------------------------------------------------------------
     * 1. HEADER
     * ------------------------------------------------------------------ */
    draw_box_top(sb, inner_w, tr->title);

    char hdr_line[512];
    const char *st_col = paused ? C_YELLOW : (m->connected ? C_GREEN : C_RED);
    const char *st_txt = paused ? tr->st_paused : (m->connected ? tr->st_connected : tr->st_disconnected);
    const char *beep_badge = beep_on ? (C_CYAN "♪ Beep ON" C_RESET) : (C_GRAY "♪ Beep OFF" C_RESET);

    snprintf(hdr_line, sizeof(hdr_line),
             "%s%s%s  %s%s%s %s%s%s (%s)  %s│%s  %s%s%s %dms  %s│%s  %s  %s│%s  %s%s%s",
             st_col, st_txt, C_RESET,
             C_GRAY, tr->lbl_iface, C_RESET, C_BOLD C_WHITE, m->ifname, C_RESET, m->driver,
             C_BORDER, C_RESET,
             C_GRAY, tr->lbl_refresh, C_RESET, interval_ms,
             C_BORDER, C_RESET,
             beep_badge,
             C_BORDER, C_RESET,
             C_GRAY, now_str, C_RESET);
    draw_box_row(sb, inner_w, hdr_line);

    /* ------------------------------------------------------------------
     * 2. SEZIONE ICONA WI-FI A TACCHE + METRICHE PRINCIPALI & BASELINE
     * ------------------------------------------------------------------ */
    int icon_col_w = 29;
    int right_col_w = inner_w - icon_col_w - 1;

    sb_append(sb, C_BORDER "├─");
    sb_repeat(sb, "─", icon_col_w - 1);
    sb_append(sb, "┬");
    sb_repeat(sb, "─", right_col_w);
    sb_append(sb, "┤" C_RESET "\n");

    /* Prepara le 9 righe della colonna destra */
    char right_rows[10][1536];
    for (int i = 0; i < 10; i++) right_rows[i][0] = '\0';

    /* Riga 0: Lettura principale RSSI, Qualità, SNR */
    if (m->connected && m->has_signal) {
        if (right_col_w >= 62) {
            snprintf(right_rows[0], sizeof(right_rows[0]),
                     "%s%sRSSI: %d dBm%s %s(%s)%s  %s%s%s %s%d%%%s  %sSNR:%s %s%d dB%s %s(%s %d%s)%s",
                     C_BOLD, sig_col, rssi, C_RESET,
                     sig_col, sig_lbl, C_RESET,
                     C_GRAY, tr->lbl_qual, C_RESET, C_BOLD C_WHITE, qual, C_RESET,
                     C_GRAY, C_RESET, (snr >= 25 ? C_GREEN : snr >= 15 ? C_YELLOW : C_RED),
                     snr, C_RESET, C_GRAY, tr->lbl_noise, noise, m->has_noise ? "dBm" : "dBm*", C_RESET);
        } else {
            snprintf(right_rows[0], sizeof(right_rows[0]),
                     "%s%s%d dBm%s %s(%s)%s %sQ:%s%s%d%%%s %sSNR:%s%s%ddB%s",
                     C_BOLD, sig_col, rssi, C_RESET,
                     sig_col, sig_lbl, C_RESET,
                     C_GRAY, C_RESET, C_BOLD C_WHITE, qual, C_RESET,
                     C_GRAY, C_RESET, (snr >= 25 ? C_GREEN : snr >= 15 ? C_YELLOW : C_RED),
                     snr, C_RESET);
        }
    } else {
        char nosig[128];
        snprintf(nosig, sizeof(nosig), tr->no_signal_fmt, m->ifname);
        snprintf(right_rows[0], sizeof(right_rows[0]), "%s%s%s%s", C_BOLD, C_RED, nosig, C_RESET);
    }

    /* Riga 1: Barra ad alta precisione */
    int bar_w = right_col_w - 17;
    if (bar_w < 16) bar_w = 16;
    if (bar_w > 56) bar_w = 56;
    char sbar[1024];
    format_signal_bar(rssi, st->has_stats, st->max_dbm,
                      st->has_baseline, st->baseline_dbm, bar_w, sbar, sizeof(sbar));
    snprintf(right_rows[1], sizeof(right_rows[1]),
             "%s-95%s [%s] %s-30 dBm%s", C_GRAY, C_RESET, sbar, C_GRAY, C_RESET);

    /* Riga 2: Legenda barra + ACK signal */
    if (m->has_ack_signal) {
        if (right_col_w >= 62) {
            snprintf(right_rows[2], sizeof(right_rows[2]),
                     "%sAvg:%s %ddBm %s│%s %sACK AP:%s %ddBm (avg %d) %s│ ┃ %s %s│%s %s%s",
                     C_GRAY, C_RESET, m->has_signal_avg ? m->signal_avg_dbm : rssi,
                     C_BORDER, C_RESET,
                     C_GRAY, C_RESET, m->ack_signal_dbm,
                     m->has_ack_signal_avg ? m->ack_signal_avg_dbm : m->ack_signal_dbm,
                     C_GRAY, tr->lbl_peak, C_MAGENTA, C_GRAY, tr->lbl_ref, C_RESET);
        } else {
            snprintf(right_rows[2], sizeof(right_rows[2]),
                     "%sAvg:%s%ddBm %sACK:%s%ddBm %s%s:%s%d%s %s┃Pk%s",
                     C_GRAY, C_RESET, m->has_signal_avg ? m->signal_avg_dbm : rssi,
                     C_GRAY, C_RESET, m->ack_signal_dbm,
                     C_GRAY, tr->lbl_noise, C_RESET, noise, m->has_noise ? "" : "*",
                     C_GRAY, C_RESET);
        }
    } else {
        snprintf(right_rows[2], sizeof(right_rows[2]),
                 "%s%s%s %d dBm  %s│%s  %s┃ %s   %s│%s Baseline%s",
                 C_GRAY, tr->lbl_avg_drv, C_RESET, m->has_signal_avg ? m->signal_avg_dbm : rssi,
                 C_BORDER, C_RESET, C_GRAY, tr->lbl_peak, C_MAGENTA, C_GRAY, C_RESET);
    }

    /* Riga 3: Statistiche sessione */
    const char *j_col = (jitter <= 1.5) ? C_GREEN : (jitter <= 3.0) ? C_YELLOW : C_RED;
    const char *j_lbl = (jitter <= 1.5) ? tr->jit_stable : (jitter <= 3.0) ? tr->jit_var : tr->jit_unstable;
    if (st->has_stats) {
        if (right_col_w >= 62) {
            snprintf(right_rows[3], sizeof(right_rows[3]),
                     "%sMin:%s %d  %sMax:%s %s%d dBm%s  %sEMA:%s %.1f  %sJitter(σ):%s %s%.2f dB (%s)%s",
                     C_GRAY, C_RESET, st->min_dbm,
                     C_GRAY, C_RESET, C_BOLD C_CYAN, st->max_dbm, C_RESET,
                     C_GRAY, C_RESET, st->ema_dbm,
                     C_GRAY, C_RESET, j_col, jitter, j_lbl, C_RESET);
        } else {
            snprintf(right_rows[3], sizeof(right_rows[3]),
                     "%sMin:%s%d %sMax:%s%s%d%s %sEMA:%s%.1f %sσ:%s%s%.1fdB%s",
                     C_GRAY, C_RESET, st->min_dbm,
                     C_GRAY, C_RESET, C_BOLD C_CYAN, st->max_dbm, C_RESET,
                     C_GRAY, C_RESET, st->ema_dbm,
                     C_GRAY, C_RESET, j_col, jitter, C_RESET);
        }
    } else {
        snprintf(right_rows[3], sizeof(right_rows[3]), "%s%s%s", C_GRAY, tr->lbl_collecting, C_RESET);
    }

    /* Riga 4: Baseline comparison (strumento chiave per posizionamento!) */
    if (st->has_baseline && m->connected && m->has_signal) {
        double delta = (double)rssi - st->baseline_dbm;
        double ratio = pow(10.0, delta / 10.0);
        const char *dcol = (delta > 0.5) ? C_GREEN : (delta < -0.5) ? C_RED : C_YELLOW;
        const char *arrow = (delta > 0.5) ? tr->base_better : (delta < -0.5) ? tr->base_worse : tr->base_same;
        snprintf(right_rows[4], sizeof(right_rows[4]),
                 "%s%s (%.1f dBm):%s %s%s%+.1f dB %s%s %s(%.2fx pwr)%s",
                 C_MAGENTA, tr->lbl_ref, st->baseline_dbm, C_RESET,
                 C_BOLD, dcol, delta, arrow, C_RESET, C_WHITE, ratio, C_RESET);
    } else {
        snprintf(right_rows[4], sizeof(right_rows[4]),
                 "%sBaseline:%s %s%s%s",
                 C_MAGENTA, C_RESET, C_GRAY, tr->base_prompt, C_RESET);
    }

    /* Riga 5: Potenza lineare + Distanza FSPL */
    if (m->connected && m->has_signal) {
        char pwr_str[32];
        format_power_watts(rssi, pwr_str, sizeof(pwr_str));
        double dist = estimate_fspl_meters(rssi, m->freq_mhz);
        snprintf(right_rows[5], sizeof(right_rows[5]),
                 "%s%s%s %s%s%s  %s│%s  %s%s%s ~%.1f m",
                 C_GRAY, tr->lbl_rx_pwr, C_RESET, C_WHITE, pwr_str, C_RESET,
                 C_BORDER, C_RESET, C_GRAY, tr->lbl_fspl, C_RESET, dist);
    }

    /* Riga 6: Separatore leggero dinamico */
    {
        StrBuf sep;
        sb_init(&sep, 512);
        sb_append(&sep, C_DARKGRAY);
        sb_repeat(&sep, "─", right_col_w - 2 > 0 ? right_col_w - 2 : 10);
        sb_append(&sep, C_RESET);
        snprintf(right_rows[6], sizeof(right_rows[6]), "%s", sep.data);
        sb_free(&sep);
    }

    /* Riga 7: Consiglio pratico dinamico */
    snprintf(right_rows[7], sizeof(right_rows[7]),
             "%s%s%s %s",
             C_YELLOW, tr->lbl_tip, C_RESET, placement_advice(m, jitter, lang));

    /* Riga 8: Messaggio di stato temporaneo o legenda tacche */
    if (st->status_msg[0] && now_monotonic() < st->status_msg_until) {
        snprintf(right_rows[8], sizeof(right_rows[8]), "%s%s▸ %s%s", C_BOLD, C_CYAN, st->status_msg, C_RESET);
    } else {
        snprintf(right_rows[8], sizeof(right_rows[8]),
                 "%s%s%s %s≥-52 %s%s · %s≥-62 %s%s · %s≥-70 %s%s · %s≥-78 %s%s · %s<-85 %s%s",
                 C_GRAY, tr->lbl_scale, C_RESET,
                 C_CYAN, tr->sc_exc, C_RESET,
                 C_GREEN, tr->sc_great, C_RESET,
                 C_LGREEN, tr->sc_good, C_RESET,
                 C_YELLOW, tr->sc_fair, C_RESET,
                 C_RED, tr->sc_crit, C_RESET);
    }

    /* Disegna le 8 righe icona Braille + 1 riga etichetta tacche sotto l'icona */
    for (int r = 0; r < 9; r++) {
        char left_cell[512];
        if (r < 8) {
            format_wifi_icon_row(r, bars, sig_col, left_cell, sizeof(left_cell));
        } else {
            const char *b1 = bars >= 1 ? sig_col : C_DARKGRAY;
            const char *b2 = bars >= 2 ? sig_col : C_DARKGRAY;
            const char *b3 = bars >= 3 ? sig_col : C_DARKGRAY;
            const char *b4 = bars >= 4 ? sig_col : C_DARKGRAY;
            const char *b5 = bars >= 5 ? sig_col : C_DARKGRAY;
            snprintf(left_cell, sizeof(left_cell),
                     "  %s▂%s%s▃%s%s▅%s%s▆%s%s█%s  %s%d/5 %s%s",
                     b1, C_RESET, b2, C_RESET, b3, C_RESET, b4, C_RESET, b5, C_RESET,
                     sig_col, bars, sig_lbl, C_RESET);
        }
        draw_box_split_row(sb, icon_col_w, right_col_w, left_cell, right_rows[r]);
    }

    /* ------------------------------------------------------------------
     * 3. SEZIONE ANTENNE MIMO (PER-CHAIN) — se supportata dal driver
     * ------------------------------------------------------------------ */
    sb_append(sb, C_BORDER "├─");
    sb_repeat(sb, "─", icon_col_w - 1);
    sb_append(sb, "┴");
    sb_repeat(sb, "─", right_col_w);
    sb_append(sb, "┤" C_RESET "\n");

    if (m->connected && m->num_chains > 0) {
        int cmin = m->chain_signal[0], cmax = m->chain_signal[0];
        for (int i = 1; i < m->num_chains; i++) {
            if (m->chain_signal[i] < cmin) cmin = m->chain_signal[i];
            if (m->chain_signal[i] > cmax) cmax = m->chain_signal[i];
        }
        int cdelta = cmax - cmin;
        const char *d_col = (cdelta <= 3) ? C_GREEN : (cdelta <= 6) ? C_YELLOW : C_RED;
        const char *d_txt = (cdelta <= 3) ? tr->mimo_bal : (cdelta <= 6) ? tr->mimo_fair : tr->mimo_unbal;

        char mimo_t[96], mimo_hdr[320];
        snprintf(mimo_t, sizeof(mimo_t), tr->mimo_hdr_fmt, m->num_chains);
        snprintf(mimo_hdr, sizeof(mimo_hdr),
                 "%s%s%s%s   %s%s%s %s%d dB (%s)%s",
                 C_BOLD, C_CYAN, mimo_t, C_RESET,
                 C_GRAY, tr->mimo_imbal, C_RESET, d_col, cdelta, d_txt, C_RESET);
        draw_box_row(sb, inner_w, mimo_hdr);

        for (int i = 0; i < m->num_chains; i += 2) {
            char row_buf[2048];
            char b0[768], b1[768];
            int cw = (inner_w - 58) / 2;
            if (cw < 8) cw = 8;
            if (cw > 24) cw = 24;

            format_signal_bar(m->chain_signal[i], false, 0, false, 0, cw, b0, sizeof(b0));
            int avg0 = (i < m->num_chains_avg) ? m->chain_signal_avg[i] : m->chain_signal[i];

            if (i + 1 < m->num_chains) {
                format_signal_bar(m->chain_signal[i + 1], false, 0, false, 0, cw, b1, sizeof(b1));
                int avg1 = (i + 1 < m->num_chains_avg) ? m->chain_signal_avg[i + 1] : m->chain_signal[i + 1];
                snprintf(row_buf, sizeof(row_buf),
                         "%sAnt %d:%s %s%3d dBm%s (avg %d) [%s]   %sAnt %d:%s %s%3d dBm%s (avg %d) [%s]",
                         C_GRAY, i, C_RESET, dbm_to_color(m->chain_signal[i]), m->chain_signal[i], C_RESET, avg0, b0,
                         C_GRAY, i + 1, C_RESET, dbm_to_color(m->chain_signal[i + 1]), m->chain_signal[i + 1], C_RESET, avg1, b1);
            } else {
                snprintf(row_buf, sizeof(row_buf),
                         "%sAnt %d:%s %s%3d dBm%s (avg %d) [%s]",
                         C_GRAY, i, C_RESET, dbm_to_color(m->chain_signal[i]), m->chain_signal[i], C_RESET, avg0, b0);
            }
            draw_box_row(sb, inner_w, row_buf);
        }
        draw_box_mid(sb, inner_w, tr->graph_title);
    } else {
        char gh[128];
        snprintf(gh, sizeof(gh), "%s%s%s%s", C_BOLD, C_CYAN, tr->graph_title, C_RESET);
        draw_box_row(sb, inner_w, gh);
    }

    /* ------------------------------------------------------------------
     * 4. GRAFICO STORICO LIVE MULTI-RIGA
     * ------------------------------------------------------------------ */
    int graph_rows = (term_rows >= 36) ? 6 : 4;
    int plot_w = inner_w - 11;
    if (plot_w > HISTORY_LEN) plot_w = HISTORY_LEN;
    if (plot_w < 20) plot_w = 20;

    static const char *vblocks[9] = { " ", "▁", "▂", "▃", "▄", "▅", "▆", "▇", "█" };
    int base_row = -1;
    if (st->has_baseline) {
        double bn = (st->baseline_dbm - (double)GRAPH_MIN_DBM) / (double)(GRAPH_MAX_DBM - GRAPH_MIN_DBM);
        if (bn < 0.0) bn = 0.0;
        if (bn > 1.0) bn = 1.0;
        base_row = (graph_rows - 1) - (int)lround(bn * (double)(graph_rows - 1));
    }

    for (int gr = 0; gr < graph_rows; gr++) {
        int row_dbm_top = GRAPH_MAX_DBM - (gr * (GRAPH_MAX_DBM - GRAPH_MIN_DBM)) / graph_rows;
        int row_dbm_bot = GRAPH_MAX_DBM - ((gr + 1) * (GRAPH_MAX_DBM - GRAPH_MIN_DBM)) / graph_rows;
        int label_dbm = (gr == 0) ? GRAPH_MAX_DBM
                      : (gr == graph_rows - 1) ? GRAPH_MIN_DBM
                      : (row_dbm_top + row_dbm_bot) / 2;

        StrBuf gl;
        sb_init(&gl, 2048);
        sb_printf(&gl, "%s%3d dBm%s %s│%s", C_GRAY, label_dbm, C_RESET, C_BORDER, C_RESET);

        for (int x = 0; x < plot_w; x++) {
            int offset_from_right = plot_w - 1 - x;
            if (offset_from_right >= st->hist_count) {
                if (gr == base_row) sb_append(&gl, C_MAGENTA "·" C_RESET);
                else sb_append(&gl, " ");
                continue;
            }
            int idx = (st->hist_head - 1 - offset_from_right + HISTORY_LEN * 2) % HISTORY_LEN;
            if (!st->history_valid[idx]) {
                sb_append(&gl, C_RED "×" C_RESET);
                continue;
            }
            int val = st->history[idx];
            const char *vc = dbm_to_color(val);
            if (val >= row_dbm_top) {
                sb_printf(&gl, "%s█%s", vc, C_RESET);
            } else if (val > row_dbm_bot) {
                double frac = (double)(val - row_dbm_bot) / (double)(row_dbm_top - row_dbm_bot);
                int lv = (int)lround(frac * 8.0);
                if (lv < 1) lv = 1;
                if (lv > 8) lv = 8;
                sb_printf(&gl, "%s%s%s", vc, vblocks[lv], C_RESET);
            } else if (gr == base_row) {
                sb_append(&gl, C_MAGENTA "┄" C_RESET);
            } else {
                sb_append(&gl, " ");
            }
        }
        draw_box_row(sb, inner_w, gl.data);
        sb_free(&gl);
    }

    /* ------------------------------------------------------------------
     * 5. DETTAGLI TECNICI COMPLETI (2 PANNELLI AFFIANCATI)
     * ------------------------------------------------------------------ */
    int left_p = inner_w / 2;
    int right_p = inner_w - left_p - 1;

    sb_append(sb, C_BORDER "├─");
    sb_repeat(sb, "─", left_p - 1);
    sb_append(sb, "┬");
    sb_repeat(sb, "─", right_p);
    sb_append(sb, "┤" C_RESET "\n");

    char p_l[7][384], p_r[7][384];
    char tx_det[128], rx_det[128], rx_tp[32], tx_tp[32], up_str[32];
    format_rate_detail(&m->tx_rate, lang, tx_det, sizeof(tx_det));
    format_rate_detail(&m->rx_rate, lang, rx_det, sizeof(rx_det));
    format_throughput(m->rx_bps, rx_tp, sizeof(rx_tp));
    format_throughput(m->tx_bps, tx_tp, sizeof(tx_tp));
    format_duration(m->connected_time_s, lang, up_str, sizeof(up_str));

    const char *ssid_disp = m->ssid;
    if (strcmp(m->ssid, "(Restricted)") == 0) ssid_disp = tr->lbl_loc_req;
    else if (strcmp(m->ssid, "(Nascosto)") == 0) ssid_disp = tr->lbl_hidden;
    else if (strcmp(m->ssid, "(Disconnesso)") == 0) ssid_disp = tr->lbl_disc_ssid;
    const char *bssid_disp = (m->ssid_restricted && strcmp(m->bssid, "N/A") == 0)
                             ? tr->lbl_protected : m->bssid;

    snprintf(p_l[0], sizeof(p_l[0]), "%s%s%s%s", C_BOLD, C_CYAN, tr->panel_net, C_RESET);
    snprintf(p_r[0], sizeof(p_r[0]), "%s%s%s%s", C_BOLD, C_CYAN, tr->panel_link, C_RESET);

    snprintf(p_l[1], sizeof(p_l[1]), "%sSSID:%s %s%s%s  %sBSSID:%s %s",
             C_GRAY, C_RESET, C_BOLD C_WHITE, ssid_disp, C_RESET, C_GRAY, C_RESET, bssid_disp);
    snprintf(p_r[1], sizeof(p_r[1]), "%sTX:%s %s%s%s", C_GRAY, C_RESET, C_WHITE, tx_det, C_RESET);

    snprintf(p_l[2], sizeof(p_l[2]), "%sStandard:%s %s%s%s",
             C_GRAY, C_RESET, C_WHITE, detect_wifi_standard(&m->tx_rate, &m->rx_rate, lang), C_RESET);
    snprintf(p_r[2], sizeof(p_r[2]), "%sRX:%s %s%s%s", C_GRAY, C_RESET, C_WHITE, rx_det, C_RESET);

    if (m->freq_mhz > 0) {
        if (m->chan_width_mhz > 0) {
            snprintf(p_l[3], sizeof(p_l[3]),
                     "%s%s%s %s · Ch %d (%u MHz) · %u MHz",
                     C_GRAY, tr->lbl_channel, C_RESET, freq_to_band(m->freq_mhz), m->channel,
                     m->freq_mhz, m->chan_width_mhz);
        } else {
            snprintf(p_l[3], sizeof(p_l[3]),
                     "%s%s%s %s · Ch %d (%u MHz)",
                     C_GRAY, tr->lbl_channel, C_RESET, freq_to_band(m->freq_mhz), m->channel,
                     m->freq_mhz);
        }
    } else if (m->channel > 0) {
        snprintf(p_l[3], sizeof(p_l[3]), "%s%s%s Ch %d", C_GRAY, tr->lbl_channel, C_RESET, m->channel);
    } else {
        snprintf(p_l[3], sizeof(p_l[3]), "%s%s%s %s", C_GRAY, tr->lbl_channel, C_RESET, tr->lbl_na);
    }
    if (m->has_expected_tp) {
        snprintf(p_r[3], sizeof(p_r[3]),
                 "%s%s%s %s%.1f Mbps%s   %sLive:%s ↓%s ↑%s",
                 C_GRAY, tr->lbl_est_tp, C_RESET, C_GREEN, m->expected_tp_mbps, C_RESET,
                 C_GRAY, C_RESET, rx_tp, tx_tp);
    } else {
        snprintf(p_r[3], sizeof(p_r[3]),
                 "%s%s%s ↓ %s   ↑ %s",
                 C_GRAY, tr->lbl_live_traffic, C_RESET, rx_tp, tx_tp);
    }

    if (m->has_tx_power) {
        snprintf(p_l[4], sizeof(p_l[4]),
                 "%sTX Power:%s %.1f dBm   %sUptime:%s %s",
                 C_GRAY, C_RESET, m->tx_power_dbm, C_GRAY, C_RESET, up_str);
    } else {
        snprintf(p_l[4], sizeof(p_l[4]), "%s%s%s %s", C_GRAY, tr->lbl_uptime_link, C_RESET, up_str);
    }
    const char *rcol = (m->live_retry_pct < 5.0) ? C_GREEN : (m->live_retry_pct < 15.0) ? C_YELLOW : C_RED;
    snprintf(p_r[4], sizeof(p_r[4]),
             "%sTX Retry:%s %s%.1f%% live%s %s(tot %.1f%% · %llu)%s",
             C_GRAY, C_RESET, rcol, m->live_retry_pct, C_RESET,
             C_GRAY, m->total_retry_pct, (unsigned long long)m->tx_retries, C_RESET);

    snprintf(p_l[5], sizeof(p_l[5]),
             "%sIP:%s %s  %sGW:%s %s",
             C_GRAY, C_RESET, m->ipv4, C_GRAY, C_RESET, m->gateway);
    snprintf(p_r[5], sizeof(p_r[5]),
             "%s%s%s TX Fail %llu · RX Drop %llu · Beacon %llu",
             C_GRAY, tr->lbl_losses, C_RESET,
             (unsigned long long)m->tx_failed,
             (unsigned long long)m->rx_drop_misc,
             (unsigned long long)m->beacon_loss);

    if (m->has_channel_busy_pct) {
        snprintf(p_l[6], sizeof(p_l[6]),
                 "%sMAC:%s %s  %sAirtime:%s %.1f%%",
                 C_GRAY, C_RESET, m->mac_str, C_GRAY, C_RESET, m->channel_busy_pct);
    } else if (m->has_bss_param) {
        snprintf(p_l[6], sizeof(p_l[6]),
                 "%sMAC:%s %s  %sDTIM:%s %u  %sBcn:%s %ums",
                 C_GRAY, C_RESET, m->mac_str, C_GRAY, C_RESET, m->dtim_period,
                 C_GRAY, C_RESET, m->beacon_interval);
    } else {
        snprintf(p_l[6], sizeof(p_l[6]), "%s%s%s %s", C_GRAY, tr->lbl_mac_local, C_RESET, m->mac_str);
    }
    snprintf(p_r[6], sizeof(p_r[6]),
             "%s%s%s RX %llu · TX %llu · %s %u ms",
             C_GRAY, tr->lbl_packets, C_RESET,
             (unsigned long long)m->rx_packets,
             (unsigned long long)m->tx_packets,
             tr->lbl_inactive, m->inactive_time_ms);

    for (int i = 0; i < 7; i++) {
        draw_box_split_row(sb, left_p, right_p, p_l[i], p_r[i]);
    }

    /* Chiudi split */
    sb_append(sb, C_BORDER "├─");
    sb_repeat(sb, "─", left_p - 1);
    sb_append(sb, "┴");
    sb_repeat(sb, "─", right_p);
    sb_append(sb, "┤" C_RESET "\n");

    /* ------------------------------------------------------------------
     * 6. CONFRONTO POSIZIONI SALVATE (se presenti)
     * ------------------------------------------------------------------ */
    if (st->num_bookmarks > 0) {
        int best_idx = 0;
        for (int i = 1; i < st->num_bookmarks; i++) {
            if (st->bookmarks[i].avg_dbm > st->bookmarks[best_idx].avg_dbm) {
                best_idx = i;
            }
        }
        char bh[192];
        snprintf(bh, sizeof(bh),
                 "%s%s%s%s   %s%s%s",
                 C_BOLD, C_CYAN, tr->bm_title, C_RESET, C_GRAY, tr->bm_export_hint, C_RESET);
        draw_box_row(sb, inner_w, bh);

        int max_show = 5;
        int start = st->num_bookmarks > max_show ? st->num_bookmarks - max_show : 0;
        for (int i = start; i < st->num_bookmarks; i++) {
            const PositionBookmark *b = &st->bookmarks[i];
            char line[384], star_buf[64];
            if (i == best_idx) {
                snprintf(star_buf, sizeof(star_buf), "%s%s%s%s", C_BOLD, C_GREEN, tr->bm_best, C_RESET);
            } else {
                star_buf[0] = '\0';
            }
            snprintf(line, sizeof(line),
                     "%s#%d%s (%s)  %sRSSI:%s %s%d dBm%s (avg %.1f, max %d, σ %.1f)  "
                     "%sSNR:%s %ddB  %sTX/RX:%s %.0f/%.0fM  %sRetry:%s %.1f%%%s",
                     C_BOLD C_WHITE, b->id, C_RESET, b->timestamp,
                     C_GRAY, C_RESET, dbm_to_color(b->rssi_dbm), b->rssi_dbm, C_RESET,
                     b->avg_dbm, b->peak_dbm, b->jitter_db,
                     C_GRAY, C_RESET, b->snr_db,
                     C_GRAY, C_RESET, b->tx_mbps, b->rx_mbps,
                     C_GRAY, C_RESET, b->retry_pct, star_buf);
            draw_box_row(sb, inner_w, line);
        }
        draw_box_mid(sb, inner_w, NULL);
    }

    /* ------------------------------------------------------------------
     * 7. FOOTER COMANDI (include [l] EN/it insieme alle altre opzioni)
     * ------------------------------------------------------------------ */
    char foot[512];
    const char *lang_tag = (lang == LANG_EN) ? "EN/it" : "IT/en";
    snprintf(foot, sizeof(foot),
             "%s[b]%s Baseline %s[m]%s %s %s[e]%s CSV %s[r]%s Reset "
             "%s[a]%s Beep %s[p]%s %s %s[+/-]%s Speed %s[Tab]%s Iface %s[l]%s %s %s[q]%s %s",
             C_BOLD C_CYAN, C_RESET,
             C_BOLD C_CYAN, C_RESET, tr->foot_save,
             C_BOLD C_CYAN, C_RESET,
             C_BOLD C_CYAN, C_RESET,
             C_BOLD C_CYAN, C_RESET,
             C_BOLD C_CYAN, C_RESET, tr->foot_pause,
             C_BOLD C_CYAN, C_RESET,
             C_BOLD C_CYAN, C_RESET,
             C_BOLD C_CYAN, C_RESET, lang_tag,
             C_BOLD C_CYAN, C_RESET, tr->foot_quit);
    draw_box_row(sb, inner_w, foot);
    draw_box_bot(sb, inner_w);

    if (!once_mode) {
        sb_append(sb, "\x1b[J");
    }
}

/* ============================================================================
 * Main & Gestione CLI / Input tastiera
 * ========================================================================== */

static void print_usage(const char *prog, UiLang lang) {
    if (lang == LANG_EN) {
        printf("WiFiMeter — Live Wi-Fi signal analyzer in pure C (Linux / Windows / macOS)\n\n"
               "Usage: %s [options]\n\n"
               "Options:\n"
               "  -i, --interface <name>   Wi-Fi interface (default: auto-detect)\n"
               "  -t, --interval <ms>      Refresh interval in ms (150..5000, default: 500)\n"
               "  -l, --lang <en|it>       UI language (default: en)\n"
               "  -b, --beep               Enable audio beep on new signal peak\n"
               "  -1, --once               Print a single snapshot and exit\n"
               "  -h, --help               Show this help\n\n"
               "Interactive keys:\n"
               "  b        Set/clear reference Baseline (live dB delta & linear power factor)\n"
               "  m        Bookmark current position for comparison\n"
               "  e        Export bookmarked positions to wifimeter_positions.csv\n"
               "  r        Reset Min/Max/Avg/Jitter statistics and history graph\n"
               "  a        Toggle audio beep on new peak signal\n"
               "  l        Switch language (IT / EN)\n"
               "  p / Spc  Pause / resume sampling\n"
               "  + / -    Increase / decrease refresh speed\n"
               "  Tab      Switch Wi-Fi interface (when multiple are present)\n"
               "  q / Esc  Quit\n",
               prog);
    } else {
        printf("WiFiMeter — Analizzatore live segnale Wi-Fi in puro C (Linux / Windows / macOS)\n\n"
               "Uso: %s [opzioni]\n\n"
               "Opzioni:\n"
               "  -i, --interface <nome>   Interfaccia Wi-Fi (default: rilevamento automatico)\n"
               "  -t, --interval <ms>      Intervallo aggiornamento in ms (150..5000, default: 500)\n"
               "  -l, --lang <en|it>       Lingua interfaccia (default: en)\n"
               "  -b, --beep               Attiva avviso acustico su nuovo picco di segnale\n"
               "  -1, --once               Stampa una singola schermata ed esce\n"
               "  -h, --help               Mostra questo aiuto\n\n"
               "Comandi interattivi:\n"
               "  b        Imposta/rimuove Baseline di riferimento per confronto dB e potenza\n"
               "  m        Salva uno snapshot della posizione corrente per confronto\n"
               "  e        Esporta le posizioni salvate in wifimeter_posizioni.csv\n"
               "  r        Azzera statistiche Min/Max/Media/Jitter e grafico\n"
               "  a        Attiva/disattiva beep acustico su nuovo record di segnale\n"
               "  l        Cambia lingua (IT / EN)\n"
               "  p / Spc  Metti in pausa o riprendi il campionamento\n"
               "  + / -    Aumenta o riduce la velocità di aggiornamento\n"
               "  Tab      Passa alla prossima interfaccia Wi-Fi (se più di una)\n"
               "  q / Esc  Esci\n",
               prog);
    }
}

int main(int argc, char **argv) {
#ifdef _WIN32
    g_orig_out_cp = GetConsoleOutputCP();
    SetConsoleOutputCP(CP_UTF8);
    atexit(term_restore);
#endif
    char req_iface[WM_IFNAME_LEN] = {0};
    int interval_ms = DEFAULT_INTERVAL_MS;
    bool beep_on = false;
    bool once_mode = false;
    bool show_help = false;
    UiLang lang = LANG_EN;

    for (int i = 1; i < argc; i++) {
        if ((strcmp(argv[i], "-i") == 0 || strcmp(argv[i], "--interface") == 0) && i + 1 < argc) {
            snprintf(req_iface, sizeof(req_iface), "%s", argv[++i]);
        } else if ((strcmp(argv[i], "-t") == 0 || strcmp(argv[i], "--interval") == 0) && i + 1 < argc) {
            interval_ms = atoi(argv[++i]);
            if (interval_ms < MIN_INTERVAL_MS) interval_ms = MIN_INTERVAL_MS;
            if (interval_ms > MAX_INTERVAL_MS) interval_ms = MAX_INTERVAL_MS;
        } else if ((strcmp(argv[i], "-l") == 0 || strcmp(argv[i], "--lang") == 0) && i + 1 < argc) {
            const char *lv = argv[++i];
            if (strcmp(lv, "en") == 0 || strcmp(lv, "EN") == 0) lang = LANG_EN;
            else if (strcmp(lv, "it") == 0 || strcmp(lv, "IT") == 0) lang = LANG_IT;
            else {
                fprintf(stderr, "Lingua non valida / Invalid language: %s (use it or en)\n", lv);
                return 1;
            }
        } else if (strcmp(argv[i], "-b") == 0 || strcmp(argv[i], "--beep") == 0) {
            beep_on = true;
        } else if (strcmp(argv[i], "-1") == 0 || strcmp(argv[i], "--once") == 0) {
            once_mode = true;
        } else if (strcmp(argv[i], "-h") == 0 || strcmp(argv[i], "--help") == 0) {
            show_help = true;
        } else {
            fprintf(stderr, "Opzione sconosciuta / Unknown option: %s (--help)\n", argv[i]);
            return 1;
        }
    }

    if (show_help) {
        print_usage(argv[0], lang);
        return 0;
    }

    /* Trova interfacce Wi-Fi */
    char ifaces[MAX_IFACES][WM_IFNAME_LEN];
    int num_ifaces = discover_wifi_interfaces(ifaces);
    int cur_iface = 0;

    if (req_iface[0] != '\0') {
        bool found = false;
        for (int i = 0; i < num_ifaces; i++) {
            if (strcmp(ifaces[i], req_iface) == 0) {
                cur_iface = i;
                found = true;
                break;
            }
        }
        if (!found) {
            if (num_ifaces < MAX_IFACES) {
                snprintf(ifaces[num_ifaces], WM_IFNAME_LEN, "%s", req_iface);
                cur_iface = num_ifaces++;
            } else {
                snprintf(ifaces[0], WM_IFNAME_LEN, "%s", req_iface);
                cur_iface = 0;
            }
        }
    } else if (num_ifaces == 0) {
        fprintf(stderr, lang == LANG_EN
                ? "Error: no Wi-Fi interface detected.\nSpecify one with: %s -i <interface>\n"
                : "Errore: nessuna interfaccia Wi-Fi rilevata.\nSpecifica manualmente con: %s -i <interfaccia>\n",
                argv[0]);
        return 1;
    }

    PlatformCtx pctx;
    platform_init(&pctx);

    AppStats stats;
    memset(&stats, 0, sizeof(stats));

    StrBuf out;
    sb_init(&out, OUT_BUF_CAP);

    WifiMetrics metrics;
    memset(&metrics, 0, sizeof(metrics));

    if (once_mode) {
#ifdef _WIN32
        SetConsoleOutputCP(CP_UTF8);
        HANDLE hOut = GetStdHandle(STD_OUTPUT_HANDLE);
        DWORD mode = 0;
        if (hOut != INVALID_HANDLE_VALUE && GetConsoleMode(hOut, &mode)) {
            SetConsoleMode(hOut, mode | ENABLE_VIRTUAL_TERMINAL_PROCESSING);
        }
#endif
        poll_wifi_metrics(&pctx, ifaces[cur_iface], &metrics, &stats);
        stats_push_sample(&stats, &metrics);
        int cols, rows;
        get_term_size(&cols, &rows);
        render_dashboard(&out, &metrics, &stats, cols, rows, interval_ms, false, beep_on, true, lang);
        term_write(out.data, out.len);
        sb_free(&out);
        platform_close(&pctx);
        return 0;
    }

#ifndef _WIN32
    struct sigaction sa;
    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = handle_signal;
    sigaction(SIGINT, &sa, NULL);
    sigaction(SIGTERM, &sa, NULL);
    sigaction(SIGWINCH, &sa, NULL);
#endif

    atexit(term_restore);
    term_enter_ui();

    bool paused = false;
    bool force_redraw = true;
    double next_poll = 0.0;
    int last_cols = 0, last_rows = 0;

    while (g_running) {
        double now = now_monotonic();
        int cur_cols = 0, cur_rows = 0;
        get_term_size(&cur_cols, &cur_rows);
        if (g_resized || (last_cols > 0 && (cur_cols != last_cols || cur_rows != last_rows))) {
            g_resized = 0;
            const char *clr = "\x1b[2J\x1b[H";
            term_write(clr, strlen(clr));
            force_redraw = true;
        }
        last_cols = cur_cols;
        last_rows = cur_rows;

        if (!paused && now >= next_poll) {
            poll_wifi_metrics(&pctx, ifaces[cur_iface], &metrics, &stats);
            bool new_peak = stats_push_sample(&stats, &metrics);
            if (beep_on && new_peak) {
                term_write("\a", 1);
            }
            next_poll = now + (double)interval_ms / 1000.0;
            force_redraw = true;
        }

        if (force_redraw) {
            render_dashboard(&out, &metrics, &stats, cur_cols, cur_rows, interval_ms, paused, beep_on, false, lang);
            term_write(out.data, out.len);
            force_redraw = false;
        }

        double wait_s = paused ? 0.15 : (next_poll - now_monotonic());
        if (wait_s < 0.01) wait_s = 0.01;
        if (wait_s > 0.20) wait_s = 0.20;

        char ch = 0;
        if (wait_for_key(wait_s, &ch)) {
            const UiStrings *tr = &STR[lang];
            switch (ch) {
                case 'q':
                case 'Q':
                case 27: /* ESC */
                    g_running = 0;
                    break;
                case 'l':
                case 'L':
                    lang = (lang == LANG_IT) ? LANG_EN : LANG_IT;
                    stats_set_msg(&stats, STR[lang].msg_lang_switched);
                    force_redraw = true;
                    break;
                case 'b':
                case 'B':
                    if (stats.has_baseline) {
                        stats.has_baseline = false;
                        stats_set_msg(&stats, tr->msg_base_off);
                    } else if (metrics.connected && metrics.has_signal) {
                        stats.has_baseline = true;
                        stats.baseline_dbm = stats.has_stats ? stats.ema_dbm : (double)metrics.signal_dbm;
                        format_wall_time(stats.baseline_time, sizeof(stats.baseline_time));
                        char msg[96];
                        snprintf(msg, sizeof(msg), tr->msg_base_set_fmt, stats.baseline_dbm);
                        stats_set_msg(&stats, msg);
                    }
                    force_redraw = true;
                    break;
                case 'm':
                case 'M':
                    add_bookmark(&stats, &metrics, lang);
                    force_redraw = true;
                    break;
                case 'e':
                case 'E':
                    export_bookmarks_csv(&stats, &metrics, lang);
                    force_redraw = true;
                    break;
                case 'r':
                case 'R':
                    stats_reset(&stats);
                    stats_set_msg(&stats, tr->msg_reset);
                    force_redraw = true;
                    break;
                case 'a':
                case 'A':
                    beep_on = !beep_on;
                    stats_set_msg(&stats, beep_on ? tr->msg_beep_on : tr->msg_beep_off);
                    force_redraw = true;
                    break;
                case 'p':
                case 'P':
                case ' ':
                    paused = !paused;
                    if (!paused) next_poll = 0.0;
                    force_redraw = true;
                    break;
                case '+':
                case '=':
                    interval_ms -= 100;
                    if (interval_ms < MIN_INTERVAL_MS) interval_ms = MIN_INTERVAL_MS;
                    next_poll = 0.0;
                    force_redraw = true;
                    break;
                case '-':
                case '_':
                    interval_ms += 100;
                    if (interval_ms > MAX_INTERVAL_MS) interval_ms = MAX_INTERVAL_MS;
                    force_redraw = true;
                    break;
                case '\t':
                    if (num_ifaces > 1) {
                        cur_iface = (cur_iface + 1) % num_ifaces;
                        stats_reset(&stats);
                        stats.has_prev = false;
                        stats.has_baseline = false;
                        next_poll = 0.0;
                        char msg[96];
                        snprintf(msg, sizeof(msg), tr->msg_iface_fmt, ifaces[cur_iface]);
                        stats_set_msg(&stats, msg);
                        force_redraw = true;
                    }
                    break;
                default:
                    break;
            }
        }
    }

    term_restore();
    sb_free(&out);
    platform_close(&pctx);
    return 0;
}
