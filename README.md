<p align="center">
  <img src="assets/wifimeter-icon.png" alt="WiFiMeter Logo" width="112" />
</p>

<h1 align="center">WiFiMeter (<code>wifimeter</code>) — v1.0.2</h1>

<p align="center">
  <strong>Real-Time Wi-Fi Signal, MIMO Chain &amp; Link-Health Analyzer for Modem &amp; Antenna Placement — Pure C11 (Linux, Windows &amp; macOS).</strong>
</p>

<p align="center">
  <a href="https://github.com/tonythewizard/wifimeter/releases/latest"><img src="https://img.shields.io/github/v/release/tonythewizard/wifimeter?color=orange" alt="Latest Release" /></a>
  <a href="https://github.com/tonythewizard/wifimeter/actions/workflows/ci.yml"><img src="https://github.com/tonythewizard/wifimeter/actions/workflows/ci.yml/badge.svg" alt="CI Status" /></a>
  <a href="LICENSE"><img src="https://img.shields.io/badge/license-MIT-blue.svg" alt="MIT License" /></a>
  <img src="https://img.shields.io/badge/C11-Zero%20External%20Deps-00599C.svg" alt="C11 Zero External Dependencies" />
  <img src="https://img.shields.io/badge/platform-Linux%20%7C%20Windows%20%7C%20macOS-2ea44f.svg" alt="Linux Windows macOS" />
  <img src="https://img.shields.io/badge/UI-EN%20%7C%20IT-informational.svg" alt="Bilingual UI EN/IT" />
</p>

<p align="center">
  <img src="assets/wifimeter-preview.png" alt="WiFiMeter Live TUI Screenshot" width="920" />
</p>

---

### Why WiFiMeter?

Most Wi-Fi signal tools either show a single crude percentage, shell out to `iw` / `netsh` / `wdutil` every second, or drag in heavy Python / `ncurses` / `libnl` runtimes. **WiFiMeter** is engineered from the ground up as a **zero-dependency ISO C11 native binary** (~45 KB) that talks directly to each OS's native wireless stack (**Linux `nl80211`**, **Windows `wlanapi` + `iphlpapi`**, **macOS `CoreWLAN`**) and turns your terminal into a precision RF alignment instrument.

#### 1. Purpose-Built for Placing Modems, Routers & External Antennas
- **Live 5-Bar Curved Wi-Fi Icon & Sub-Character dBm Meter:** Instant visual signal grade (`EXCELLENT` → `CRITICAL`) paired with a smooth sub-character horizontal gauge (`-95` to `-30 dBm`) featuring live **Peak Hold (`┃`)** and **Baseline (`│`)** markers.
- **Reference Baseline Mode (`[b]`):** Lock your starting position before moving a router or angling external antennas. WiFiMeter displays the exact **dB gain/loss** (`▲ BETTER` / `▼ WORSE`) AND the **linear RF power multiplier** (`+3 dB = 2.00×`, `+6 dB = 3.98×`) in real time.
- **Per-Antenna MIMO Chain Balance:** Directly parses `NL80211_STA_INFO_CHAIN_SIGNAL` and `CHAIN_SIGNAL_AVG` to display each radio chain (`Ant 0`, `Ant 1`, …) with individual bars and **MIMO Imbalance (`Δ dB`)** — keeping `Δ ≤ 3 dB` ensures optimal 2×2 / 3×3 spatial streams.
- **Position Bookmarks & CSV Comparison (`[m]`, `[e]`):** Snapshot multiple rooms, heights, or antenna angles into a live comparison table that automatically highlights the winning spot (`★ BEST`), and export all measurements to CSV.
- **Peak Audio Beep (`[a]` / `--beep`):** Optional terminal bell whenever a new peak RSSI is achieved — handy while adjusting a router across the room.

#### 2. Deep Kernel-Direct RF & Link-Health Telemetry
- **Stability Diagnostics (Welford Online Variance):** Tracks **Min**, **Max**, **EMA**, and real-time **Jitter (`σ` in dB)** (`Stable` / `Variable` / `Unstable`) so you spot multipath fading immediately — a rock-solid `-61 dBm (σ = 0.4 dB)` easily outperforms a noisy `-58 dBm` swinging by `±5 dB`.
- **Interference & Retry Detection:** Computes **live & cumulative TX Retry Rate (%)** alongside TX Failures, RX Misc Drops, Beacon Loss, AP ACK Signal (`last` / `avg`), SNR, Noise Floor (from `NL80211_CMD_GET_SURVEY`, with clearly marked `-95 dBm*` estimate when hardware noise is unreported), RX power in `pW / nW / µW`, and equivalent FSPL distance.
- **Full Wi-Fi 4/5/6/7 Rate Inspection:** Decodes `TX` and `RX` bitrates with exact **MCS index, NSS (`1×1` / `2×2` / `4×4`), channel width (`20–320 MHz`), Guard Interval (`0.8 / 1.6 / 3.2 µs`)**, kernel expected throughput, and live `↓ / ↑` traffic.

#### 3. Cross-Platform Efficiency & Zero Third-Party Dependencies
- **Native OS APIs Only:** Uses solely system headers/libraries — **Linux** (`libc` + `libm`, raw `nl80211`), **Windows** (`wlanapi`, `iphlpapi`, `ws2_32`), **macOS** (`CoreWLAN`, `Foundation`). No `libnl`, no `ncurses`, no subprocesses, no Python.
- **Flicker-Free Double-Buffered TUI:** Renders the entire frame into a single memory buffer and flushes in one write call on the alternate screen buffer (with UTF-8 + Virtual Terminal ANSI support on Windows 10/11), cleanly restoring terminal state on exit and adapting live to terminal resizes.
- **Instant Bilingual UI (`EN` / `IT`):** Defaults to English; press **`l`** at any time to toggle smoothly between **English** and **Italian** without resetting your session stats, baseline, or history (or launch with `--lang it`).
- **Graceful Fallback:** On Linux, falls back to `/proc/net/wireless` on legacy WEXT-only drivers and resolves hidden/driver-omitted SSIDs via `NL80211_CMD_GET_SCAN`.

---

## Quick Start

### Prebuilt Binaries (Recommended)
Download ready-to-run standalone binaries + `SHA256SUMS.txt` from [**GitHub Releases**](https://github.com/tonythewizard/wifimeter/releases/latest):
- **Windows (x86_64):** `wifimeter-windows-x86_64.exe` *(standalone, no DLLs required)*
- **Linux (x86_64):** `wifimeter-linux-x86_64`
- **macOS (Apple Silicon & Intel):** `wifimeter-macos-universal`

### Build from Source — Linux
Requires `gcc` (or `clang`), standard Linux headers (`linux/nl80211.h`), and `make` — **no root privileges needed**:

```bash
git clone https://github.com/tonythewizard/wifimeter.git
cd wifimeter
make
./wifimeter
```

Install into `~/.local/bin`:
```bash
make install
```

### Windows (10 / 11)
Works natively in **Windows Terminal**, PowerShell, or `cmd.exe` — zero external libraries required:

```powershell
# MinGW-w64 (MSYS2 / GCC)
windres wifimeter.rc -O coff -o wifimeter_res.o
gcc -O2 -Wall -Wextra -std=c11 -o wifimeter.exe wifimeter.c wifimeter_res.o -lwlanapi -liphlpapi -lws2_32 -lm

# Or MSVC (Developer Command Prompt)
rc /nologo /fo wifimeter.res wifimeter.rc
cl /O2 /W3 /utf-8 /Fe:wifimeter.exe wifimeter.c wifimeter.res wlanapi.lib iphlpapi.lib ws2_32.lib

.\wifimeter.exe
```

> **Windows 11 24H2+ Privacy Note:** Starting with Windows 11 24H2, Microsoft restricts `WlanQueryInterface` SSID/BSSID queries behind Location Services (`ms-settings:privacy-location`) or Administrator privileges. Live signal strength (RSSI in dBm), signal bars, history graph, channel/band, TX/RX link speed, live traffic, IPv4, gateway, and MAC work out of the box without admin or location permission; enable Windows Location or run as Administrator to also display SSID, BSSID, and Wi-Fi standard.

### macOS (Apple Silicon & Intel)
Requires Xcode Command Line Tools (`xcode-select --install`):

```bash
git clone https://github.com/tonythewizard/wifimeter.git
cd wifimeter
make
./wifimeter
```

> **macOS Privacy Note:** Starting with macOS 14 Sonoma, Apple requires Location Services permission for terminal apps to read SSID/BSSID; signal strength (RSSI), hardware noise floor, SNR, channel, width, and TX rate work immediately regardless.

### CLI Options
```text
Usage: wifimeter [options]

Options:
  -i, --interface <name>   Wi-Fi interface (default: auto-detect)
  -t, --interval <ms>      Refresh interval in ms (150..5000, default: 500)
  -l, --lang <en|it>       UI language (default: en)
  -b, --beep               Enable audio beep on new signal peak
  -1, --once               Print a single snapshot and exit
  -h, --help               Show help
```

Examples:
```bash
# Fast 200 ms sampling with peak audio cue for live antenna alignment
wifimeter -t 200 --beep

# Start directly in Italian on a specific interface
wifimeter -i wlan0 --lang it

# Single snapshot (great for scripts or quick checks)
wifimeter --once
```

---

## Interactive Controls

| Key | Action |
| --- | --- |
| `b` | Lock / clear reference **Baseline** (shows live `Δ dB` and linear power factor) |
| `m` | **Save** current position snapshot to the comparison table (`★ BEST` auto-highlighted) |
| `e` | **Export** saved positions to `./wifimeter_positions.csv` (or `wifimeter_posizioni.csv` in IT) |
| `r` | **Reset** Min / Max / EMA / Jitter statistics and rolling history graph |
| `a` | Toggle audio **Beep** on new peak signal |
| `p` / `Space` | **Pause** / resume live sampling |
| `+` / `-` | Increase / decrease refresh rate (`150 ms` – `5000 ms`) |
| `Tab` | Switch between wireless interfaces (when multiple adapters are present) |
| `l` | Toggle language live (**`EN`** ↔ **`IT`**) |
| `q` / `Esc` | Quit and cleanly restore terminal |

---

## Signal & Placement Reference Guide

| RSSI (dBm) | Bars | Grade | Practical Meaning |
| --- | :---: | --- | --- |
| `≥ -52 dBm` | `5/5` | **EXCELLENT** | Maximum MCS/QAM, ideal for 160 MHz & multi-gigabit Wi-Fi 6/7 |
| `-53` to `-62 dBm` | `4/5` | **GREAT** | High throughput (`80 MHz`, `2×2` MIMO), very low retry rate |
| `-63` to `-70 dBm` | `3/5` | **GOOD** | Reliable everyday use; small router/antenna tweaks often gain `+3..6 dB` |
| `-71` to `-78 dBm` | `2/5` | **FAIR** | Reduced modulation & higher retries; raise router or reduce wall obstructions |
| `-79` to `-85 dBm` | `1/5` | **WEAK** | Unstable 5 GHz link; reposition AP, switch band, or add a mesh node |
| `< -85 dBm` | `0/5` | **CRITICAL** | Near disconnect threshold |

> **Tip:** Every **`+3 dB`** gain doubles received RF power; **`+6 dB`** quadruples it. Always watch **TX Retry %** and **MIMO Imbalance (`Δ dB`)** alongside RSSI — a clean `80 MHz` channel with `1–2%` retries frequently delivers higher real-world speed and lower latency than a congested `160 MHz` channel at `20%+` retries.

---

## Architecture & Platform Capabilities

| Capability | Linux (`nl80211`) | Windows (`wlanapi` + `iphlpapi`) | macOS (`CoreWLAN`) |
| --- | :---: | :---: | :---: |
| **Live RSSI (dBm), Bars, History Graph, Baseline, Jitter, Bookmarks, CSV** | ✅ | ✅ | ✅ |
| **SSID, BSSID, Wi-Fi Standard (4/5/6/7), Band, Channel, IPv4, Gateway, MAC** | ✅ | ✅ | ✅* |
| **Live RX / TX Throughput & Packet / Error Counters** | ✅ | ✅ | ✅ |
| **TX / RX Link Bitrate** | ✅ TX & RX + MCS/NSS/GI | ✅ TX & RX | ✅ TX |
| **Hardware Noise Floor & Real SNR** | ✅ *(driver survey / est.)* | Estimated (`-95 dBm*`) | ✅ Native |
| **Per-Antenna MIMO Chains (`Ant 0..N`) & `Δ dB` Imbalance** | ✅ | — *(OS API limit)* | — *(OS API limit)* |
| **Live TX Retry Rate & AP ACK Signal** | ✅ | — *(OS API limit)* | — *(OS API limit)* |

*\*macOS may redact SSID/BSSID unless Location Services are enabled for your terminal app.*

---

## License

Open-source under the **MIT License** — see [`LICENSE`](LICENSE).
