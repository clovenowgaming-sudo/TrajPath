# TrajPath

Geode mod: Trajectory + Pathfinder + Macro recorder/player untuk Geometry
Dash, dioptimasi buat device low-end, dengan macro recorder yang merekam
momen kematian secara eksplisit (fix bug yang ada di uvBot/XDBot-style bots
di mana frame kematian nggak kerekam dan bisa desync pas direplay).

- Target: **Geode 6.1.0**, **Geometry Dash 2.2091**
- Macro format: [GDReplayFormat / gdr2](https://github.com/maxnut/GDReplayFormat)
  (divendor langsung di `libs/GDReplayFormat`, jadi CI nggak perlu fetch dari
  GitHub tiap build)

## Fitur

### Trajectory
Dua garis prediksi (tahan jump / lepas jump) digambar dari simulasi ghost
player, tapi:
- cuma dihitung ulang tiap N frame (`trajectory-update-interval`, default 3,
  dipaksa minimal 4 kalau Performance Mode nyala) — bukan tiap frame kayak
  mod lain,
- panjang simulasi default 40 step (dipaksa maks 25 di Performance Mode),
  bukan 100 kayak kebanyakan trajectory mod,
- nggak gambar overlay hitbox/oriented-box tiap step, cuma garis jalurnya.

Semua ini bisa diatur dari Mod Settings atau tab **Trajectory** di panel
(buka lewat tombol **T** di pause menu).

### Pathfinder (Auto Assist) — eksperimental
Tiap frame fisika, bot simulasi dua cabang singkat ke depan sejauh
`pathfinder-lookahead` step: lanjut state tombol sekarang, atau toggle
sekarang. Bot pilih cabang yang nggak bikin ghost-nya mati. Ini **bukan**
solver level penuh — cocok buat obstacle dengan timing longgar, belum tentu
bisa nembus level dengan timing presisi tinggi.

### Macro (Record/Replay)
- Input direkam sebagai event (bukan posisi tiap frame), plus
  `PhysicsInput` extension dari GDReplayFormat (posisi/rotasi/velocity di
  momen tombol ditekan) buat validasi/correction.
- **Frame kematian direkam eksplisit** ke field `deaths` bawaan
  GDReplayFormat — bukan ditebak dari hasil reset level. Pas playback, bot
  maksa `destroyPlayer` persis di frame yang kerekam itu, jadi momen mati
  selalu sinkron walau ada sedikit divergensi fisika.
- File disimpan ke `<save dir mod>/macros/<nama>.gdr2`, lewat tab **Macro**
  di panel.

## Build

```bash
# butuh Geode CLI + SDK 6.1.0 ter-install, lihat https://docs.geode-sdk.org
geode build
```

Project sudah pakai GitHub Actions (`.github/workflows/build.yml`) buat
build otomatis Android32 / Android64 / Windows tiap push.

## Struktur

```
TrajPath/
├─ mod.json
├─ CMakeLists.txt
├─ src/
│  ├─ main.cpp          # entry point + reload settings
│  ├─ Globals.hpp        # state & setting cache bersama
│  ├─ Trajectory.cpp      # garis prediksi, optimized
│  ├─ Pathfinder.cpp      # auto-assist lookahead
│  ├─ Macro.cpp           # record/replay + fix death frame
│  ├─ UI.cpp              # panel 3 tab (popup)
│  └─ PauseButton.cpp     # tombol toggle di pause menu
└─ libs/GDReplayFormat/    # vendored, header-only
```

## Catatan penting

Binding GD (`Geode/modify/...`) berubah-ubah tiap update game & tiap rilis
Geode SDK. Source ini ditulis mengikuti pola yang sudah terbukti dipakai di
bot-bot Geode populer (uvBot dkk) untuk GD 2.2091 / Geode 6.1.0, tapi kalau
`geode build` nunjukin error signature mismatch (nama member/method beda),
itu normal di modding GD — tinggal cocokkan ke bindings terbaru
(`GEODE_SDK/bindings`) dan rebuild. Ini bagian rutin dari dev mod GD, bukan
tanda source-nya salah total.
