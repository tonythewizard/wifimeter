/*
 * wifimeter_types.h - Shared platform-independent structures for WiFiMeter
 */
#ifndef WIFIMETER_TYPES_H
#define WIFIMETER_TYPES_H

#include <stdbool.h>
#include <stdint.h>

#define MAX_IFACES          16
#define WM_IFNAME_LEN       64
#define MAX_CHAINS          8

typedef struct {
    bool valid;
    double mbps;
    uint8_t mcs;
    uint8_t nss;
    uint16_t width_mhz;
    bool is_eht;
    bool is_he;
    bool is_vht;
    bool is_ht;
    bool short_gi;
    int8_t gi_code; /* HE/EHT GI enum */
    bool has_mcs;
    bool has_nss;
    bool has_phy;
} RateInfo;

typedef struct {
    bool connected;
    bool ssid_restricted;
    bool from_nl80211;
    char ifname[WM_IFNAME_LEN];
    unsigned int ifindex;
    char driver[64];
    char mac_str[24];
    char ipv4[32];
    char gateway[32];

    char ssid[64];
    char bssid[24];
    uint32_t iftype;
    uint32_t freq_mhz;
    uint32_t center_freq1_mhz;
    uint16_t chan_width_mhz;
    int channel;
    double tx_power_dbm;
    bool has_tx_power;

    /* Signal */
    bool has_signal;
    int signal_dbm;
    bool has_signal_avg;
    int signal_avg_dbm;
    bool has_ack_signal;
    int ack_signal_dbm;
    bool has_ack_signal_avg;
    int ack_signal_avg_dbm;
    bool has_beacon_signal;
    int beacon_signal_dbm;

    /* Per-chain / MIMO */
    int num_chains;
    int chain_signal[MAX_CHAINS];
    int num_chains_avg;
    int chain_signal_avg[MAX_CHAINS];

    /* Survey / Noise */
    bool has_noise;
    int noise_dbm;
    bool has_survey_time;
    uint64_t survey_active_ms;
    uint64_t survey_busy_ms;
    uint64_t survey_rx_ms;
    uint64_t survey_tx_ms;

    /* Rates & Traffic */
    RateInfo tx_rate;
    RateInfo rx_rate;
    bool has_expected_tp;
    double expected_tp_mbps;

    uint64_t rx_bytes;
    uint64_t tx_bytes;
    uint64_t rx_packets;
    uint64_t tx_packets;
    uint64_t tx_retries;
    uint64_t tx_failed;
    uint64_t rx_drop_misc;
    uint64_t beacon_loss;
    uint32_t connected_time_s;
    uint32_t inactive_time_ms;
    uint16_t beacon_interval;
    uint8_t dtim_period;
    bool has_bss_param;

    /* Time-delta derived metrics */
    double rx_bps;
    double tx_bps;
    double live_retry_pct;
    double total_retry_pct;
    double channel_busy_pct;
    bool has_channel_busy_pct;
} WifiMetrics;

#ifdef __APPLE__
int macos_discover_wifi_interfaces(char ifaces[MAX_IFACES][WM_IFNAME_LEN]);
void macos_poll_wifi_metrics(const char *ifname, WifiMetrics *m);
#endif

#endif /* WIFIMETER_TYPES_H */
