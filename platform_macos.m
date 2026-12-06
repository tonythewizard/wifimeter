/*
 * platform_macos.m - macOS CoreWLAN + BSD network backend for WiFiMeter
 */
#import <CoreWLAN/CoreWLAN.h>
#import <Foundation/Foundation.h>

#include <arpa/inet.h>
#include <ifaddrs.h>
#include <math.h>
#include <net/if.h>
#include <net/if_dl.h>
#include <net/route.h>
#include <netinet/in.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/sysctl.h>

#include "wifimeter_types.h"

static uint32_t macos_channel_to_freq(NSInteger ch, CWChannelBand band) {
    if (band == kCWChannelBand2GHz) {
        if (ch == 14) return 2484;
        if (ch >= 1 && ch <= 13) return (uint32_t)(2407 + ch * 5);
    } else if (band == kCWChannelBand5GHz) {
        if (ch >= 32 && ch <= 177) return (uint32_t)(5000 + ch * 5);
    } else if ((NSInteger)band == 3) { /* kCWChannelBand6GHz */
        if (ch == 2) return 5935;
        if (ch >= 1 && ch <= 233) return (uint32_t)(5950 + ch * 5);
    }
    return 0;
}

static uint16_t macos_width_to_mhz(CWChannelWidth w) {
    switch (w) {
        case kCWChannelWidth20MHz:  return 20;
        case kCWChannelWidth40MHz:  return 40;
        case kCWChannelWidth80MHz:  return 80;
        case kCWChannelWidth160MHz: return 160;
        default:                    return 20;
    }
}

static void macos_read_ifaddrs_stats(const char *ifname, WifiMetrics *m) {
    struct ifaddrs *ifaddr = NULL;
    if (getifaddrs(&ifaddr) != 0) return;

    for (struct ifaddrs *ifa = ifaddr; ifa != NULL; ifa = ifa->ifa_next) {
        if (!ifa->ifa_name || strcmp(ifa->ifa_name, ifname) != 0 || !ifa->ifa_addr) continue;
        if (ifa->ifa_addr->sa_family == AF_INET) {
            struct sockaddr_in *sin = (struct sockaddr_in *)ifa->ifa_addr;
            inet_ntop(AF_INET, &sin->sin_addr, m->ipv4, (socklen_t)sizeof(m->ipv4));
        } else if (ifa->ifa_addr->sa_family == AF_LINK && ifa->ifa_data) {
            struct if_data *ifd = (struct if_data *)ifa->ifa_data;
            m->rx_bytes = ifd->ifi_ibytes;
            m->tx_bytes = ifd->ifi_obytes;
            m->rx_packets = ifd->ifi_ipackets;
            m->tx_packets = ifd->ifi_opackets;
            m->rx_drop_misc = ifd->ifi_ierrors + ifd->ifi_iqdrops;
            m->tx_failed = ifd->ifi_oerrors;
        }
    }
    freeifaddrs(ifaddr);
}

static void macos_read_default_gateway(char *gw_buf, size_t sz) {
    int mib[6] = { CTL_NET, PF_ROUTE, 0, AF_INET, NET_RT_FLAGS, RTF_GATEWAY };
    size_t len = 0;
    if (sysctl(mib, 6, NULL, &len, NULL, 0) != 0 || len == 0) return;

    char *buf = malloc(len);
    if (!buf) return;
    if (sysctl(mib, 6, buf, &len, NULL, 0) == 0) {
        char *end = buf + len;
        for (char *p = buf; p < end; ) {
            struct rt_msghdr *rtm = (struct rt_msghdr *)p;
            if (rtm->rtm_msglen == 0) break;
            struct sockaddr *sa = (struct sockaddr *)(rtm + 1);
            struct sockaddr_in *dst = NULL;
            struct sockaddr_in *gw = NULL;
            for (int i = 0; i < RTAX_MAX; i++) {
                if (rtm->rtm_addrs & (1 << i)) {
                    if (i == RTAX_DST && sa->sa_family == AF_INET) dst = (struct sockaddr_in *)sa;
                    if (i == RTAX_GATEWAY && sa->sa_family == AF_INET) gw = (struct sockaddr_in *)sa;
                    size_t step = sa->sa_len ? (size_t)((sa->sa_len + sizeof(uint32_t) - 1) & ~(sizeof(uint32_t) - 1)) : sizeof(uint32_t);
                    sa = (struct sockaddr *)((char *)sa + step);
                }
            }
            if (dst && gw && dst->sin_addr.s_addr == 0) {
                inet_ntop(AF_INET, &gw->sin_addr, gw_buf, (socklen_t)sz);
                break;
            }
            p += rtm->rtm_msglen;
        }
    }
    free(buf);
}

int macos_discover_wifi_interfaces(char ifaces[MAX_IFACES][WM_IFNAME_LEN]) {
    @autoreleasepool {
        int count = 0;
        NSArray<NSString *> *names = [[CWWiFiClient sharedWiFiClient] interfaceNames];
        for (NSString *name in names) {
            if (count >= MAX_IFACES) break;
            const char *utf8 = [name UTF8String];
            if (utf8 && utf8[0]) {
                snprintf(ifaces[count], WM_IFNAME_LEN, "%s", utf8);
                count++;
            }
        }
        if (count == 0) {
            CWInterface *def = [[CWWiFiClient sharedWiFiClient] interface];
            if (def && def.interfaceName) {
                const char *utf8 = [def.interfaceName UTF8String];
                if (utf8 && utf8[0]) {
                    snprintf(ifaces[count], WM_IFNAME_LEN, "%s", utf8);
                    count++;
                }
            }
        }
        return count;
    }
}

void macos_poll_wifi_metrics(const char *ifname, WifiMetrics *m) {
    @autoreleasepool {
        snprintf(m->driver, sizeof(m->driver), "CoreWLAN");
        snprintf(m->ipv4, sizeof(m->ipv4), "N/A");
        snprintf(m->gateway, sizeof(m->gateway), "N/A");
        snprintf(m->mac_str, sizeof(m->mac_str), "N/A");
        snprintf(m->bssid, sizeof(m->bssid), "N/A");

        macos_read_ifaddrs_stats(ifname, m);
        macos_read_default_gateway(m->gateway, sizeof(m->gateway));

        NSString *nsName = [NSString stringWithUTF8String:ifname];
        CWInterface *iface = [[CWWiFiClient sharedWiFiClient] interfaceWithName:nsName];
        if (!iface) iface = [[CWWiFiClient sharedWiFiClient] interface];
        if (!iface) return;

        if (iface.hardwareAddress) {
            snprintf(m->mac_str, sizeof(m->mac_str), "%s", [iface.hardwareAddress UTF8String]);
        }

        NSInteger rssi = iface.rssiValue;
        NSInteger noise = iface.noiseMeasurement;
        bool active = iface.serviceActive && (rssi < 0 && rssi > -128);
        m->connected = active;

        if (!active) return;

        m->signal_dbm = (int)rssi;
        m->has_signal = true;

        if (noise < 0 && noise > -130) {
            m->noise_dbm = (int)noise;
            m->has_noise = true;
        }

        if (iface.ssid && iface.ssid.length > 0) {
            snprintf(m->ssid, sizeof(m->ssid), "%s", [iface.ssid UTF8String]);
        }
        if (iface.bssid && iface.bssid.length > 0) {
            snprintf(m->bssid, sizeof(m->bssid), "%s", [iface.bssid UTF8String]);
        }

        CWChannel *ch = iface.wlanChannel;
        if (ch) {
            m->channel = (int)ch.channelNumber;
            m->freq_mhz = macos_channel_to_freq(ch.channelNumber, ch.channelBand);
            m->chan_width_mhz = macos_width_to_mhz(ch.channelWidth);
        }

        NSInteger tx_mw = iface.transmitPower;
        if (tx_mw > 0) {
            m->tx_power_dbm = 10.0 * log10((double)tx_mw);
            m->has_tx_power = true;
        }

        double tx_mbps = iface.transmitRate;
        if (tx_mbps > 0.0) {
            m->tx_rate.valid = true;
            m->tx_rate.mbps = tx_mbps;
            m->tx_rate.width_mhz = m->chan_width_mhz ? m->chan_width_mhz : 20;
            NSInteger phy = (NSInteger)iface.activePHYMode;
            if (phy == (NSInteger)kCWPHYMode11n) { m->tx_rate.is_ht = true; m->tx_rate.has_phy = true; }
            else if (phy == (NSInteger)kCWPHYMode11ac) { m->tx_rate.is_vht = true; m->tx_rate.has_phy = true; }
            else if (phy == 6) { m->tx_rate.is_he = true; m->tx_rate.has_phy = true; } /* kCWPHYMode11ax */
            else if (phy > 0) { m->tx_rate.has_phy = true; }
        }
    }
}
