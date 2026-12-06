<h1 align="center">WiFiMeter (<code>wifimeter</code>)</h1>

<p align="center">
  <strong>Analizzatore Live del Segnale Wi-Fi, Antenne MIMO e Salute Link per Posizionamento Modem &amp; Antenne — 100% Puro C11 (Linux <code>nl80211</code>).</strong>
</p>

<p align="center">
  <a href="https://github.com/tonythewizard/wifimeter/actions/workflows/ci.yml"><img src="https://github.com/tonythewizard/wifimeter/actions/workflows/ci.yml/badge.svg" alt="CI Status" /></a>
  <a href="LICENSE"><img src="https://img.shields.io/badge/license-MIT-blue.svg" alt="Licenza MIT" /></a>
  <img src="https://img.shields.io/badge/C11-Zero%20Dipendenze-00599C.svg" alt="C11 Zero Dipendenze" />
  <img src="https://img.shields.io/badge/Linux-nl80211%20Diretto-2ea44f.svg" alt="Linux nl80211 Diretto" />
  <a href="README.md"><img src="https://img.shields.io/badge/lang-EN%20%7C%20IT-informational.svg" alt="Bilingue EN/IT" /></a>
</p>

<p align="center">
  <img src="assets/wifimeter-preview.png" alt="Anteprima TUI Live WiFiMeter" width="920" />
</p>

---

### Perché WiFiMeter?

**WiFiMeter** è un singolo eseguibile in **puro C11** (~45 KB) senza alcuna dipendenza esterna (`libnl`, `ncurses`, `iw` o Python non servono): interroga direttamente il kernel Linux tramite socket `AF_NETLINK` (`nl80211`) e trasforma il terminale in uno strumento preciso per **posizionare modem, router, ripetitori e antenne MIMO esterne**.

- **Icona Wi-Fi a 5 tacche ad archi live** + barra orizzontale sub-carattere (`-95` → `-30 dBm`) con marcatori di **Picco (`┃`)** e **Baseline (`│`)**.
- **Modalità Baseline (`[b]`)**: fissa il segnale prima di spostare il modem o ruotare le antenne per vedere in tempo reale il **guadagno/perdita in dB** (`▲ MIGLIORE` / `▼ PEGGIORE`) e il **moltiplicatore di potenza lineare** (`+3 dB = 2×`, `+6 dB = 4×`).
- **Monitor singole antenne MIMO (Per-Chain)**: mostra `Ant 0`, `Ant 1`, … separatamente con **sbilanciamento MIMO (`Δ dB`)** per massimizzare il 2×2 / 3×3.
- **Grafico storico live multi-riga**, statistiche **Min / Max / EMA / Jitter (`σ` in dB)**, SNR, Noise Floor, ACK AP, potenza RX (`pW / nW / µW`) e distanza FSPL equivalente.
- **Salute link completa**: Wi-Fi 4/5/6/7, banda, canale, ampiezza (`20–320 MHz`), TX/RX bitrate con MCS/NSS/GI, throughput stimato, traffico live `↓ / ↑`, **TX Retry Rate live e totale**, perdite pacchetti e beacon loss.
- **Confronto posizioni & export CSV (`[m]`, `[e]`)**: salva più punti della casa nella tabella a schermo (evidenzia `★ MIGLIORE`) ed esportali in CSV.
- **Bilingue EN / IT istantaneo (`[l]`)**: parte in inglese (default internazionale) ma premi **`l`** in qualsiasi momento dalla barra in basso (`[l] EN/it`) oppure avvia con `wifimeter --lang it`.

---

## Compilazione e avvio rapido

Richiede solo `gcc` (o `clang`), header standard Linux (`linux/nl80211.h`) e `make` — **nessun privilegio di root richiesto**:

```bash
git clone https://github.com/tonythewizard/wifimeter.git
cd wifimeter
make
./wifimeter --lang it
```

Installazione in `~/.local/bin`:

```bash
make install
```

## Comandi rapidi

| Tasto | Azione |
| --- | --- |
| `b` | Fissa / rimuove la **Baseline** di riferimento |
| `m` | **Salva** la posizione corrente nella tabella di confronto |
| `e` | **Esporta** le posizioni salvate in CSV |
| `r` | **Azzera** statistiche Min/Max/EMA/Jitter e grafico |
| `a` | Attiva / disattiva **Beep** acustico su nuovo picco |
| `p` / `Spazio` | **Pausa** / riprendi |
| `+` / `-` | Aumenta / riduce velocità di campionamento (`150–5000 ms`) |
| `Tab` | Cambia interfaccia Wi-Fi (se presenti più schede) |
| `l` | Cambia lingua live (**`EN`** ↔ **`IT`**) |
| `q` / `Esc` | Esci |

---

## Licenza

Open-source sotto **Licenza MIT** — vedi [`LICENSE`](LICENSE).

> 🇬🇧 English documentation: [`README.md`](README.md).
