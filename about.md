# TrajPath

Mod Geode buat Geometry Dash yang gabungin tiga alat:

- **Trajectory** — garis prediksi jalur jump (hijau = tahan, merah = lepas),
  dioptimasi biar tetap 60fps di HP kentang (lihat tab Trajectory / Mod
  Settings buat atur Performance Mode, panjang, dan interval update).
- **Pathfinder (Auto Assist)** — bot bantu ambil keputusan jump berbasis
  simulasi lookahead singkat. Eksperimental, bukan auto-complete level.
- **Macro (Record/Replay)** — pakai format [GDReplayFormat (gdr2)]
  (https://github.com/maxnut/GDReplayFormat), dengan frame kematian
  direkam eksplisit (bukan ditebak ulang dari posisi), jadi momen mati
  pas direplay selalu sinkron ke rekaman asli.

Tekan tombol **T** di pause menu buat buka/tutup panelnya kapan aja.
