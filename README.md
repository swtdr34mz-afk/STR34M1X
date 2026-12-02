# STR34M1X

**Your mix bus, live on your phone.** A free SWTD AUDIO plugin by **swtdr34mz** (idea: Mywpmusic on Discord).

Put STR34M1X last on the mix bus, scan the QR code with your phone (same WiFi), tap **TAP TO LISTEN** – the phone
plays the mix in real time. No app, no upload, no bouncing. Connect the phone to the car's Bluetooth and you have a
car check while you mix.

![STR34M1X](docs/panel.png)

- **PHONE** – the QR code and the address; several phones can listen at once; NET picks another network address.
- **LOUDNESS** – short-term, integrated and peak after ITU-R BS.1770; the needle shows the short-term against the
  platform's target (0 = target). The integrated starts again on every play (or RESET).
- **TRANSLATION** – BASS LOST: how much of the mix lies below what a phone speaker can play. MONO LOSS: how much
  vanishes when left and right are summed.
- **LISTEN** – SOURCE (your mix or the reference), MONO, **PLAYS ON** (what Spotify, YouTube, Apple Music, TikTok and
  Instagram do to its loudness on playback; TikTok and Instagram also cut the top like their codecs) and
  **SPEAKER SIM** (a rough phone, laptop, earbuds or car on your monitors – the phone never gets it).
- **REFERENCE** – load a track (WAV, AIFF, FLAC, MP3, OGG), level-matched to your mix (MATCH) plus TRIM; it plays
  while the song plays.
- **NOTES** – tap BASS, VOCAL, HARSH … (or type) on the phone; each note lands here at its song position and is kept
  with the project. COPY puts them on the clipboard.

Everything stays on your network: the plugin is a small web server only your home network reaches. The phone page
is in the plugin itself.

## Download

[Releases](https://github.com/swtdr34mz-afk/STR34M1X/releases) → the newest → **STR34M1X-…-Windows.zip** (VST3),
**STR34M1X-…-macOS.pkg** (VST3, AU, Standalone) or **STR34M1X-…-Linux.tar.gz** (VST3, LV2, Standalone).

- **Windows:** the first time, Windows asks whether your DAW may use the network – allow it for private networks.
- **Mac:** the first time, macOS asks whether your DAW may find devices on the local network – allow it.
- **iPhone:** silent switch off (or it plays nothing), auto-lock off while you listen.

## Build

```
cmake -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build --config Release
```

- `dsp/pocket.h` / `pocket.c` – the engine: the loudness, the platforms, the reference's matching, the meters, the
  speaker simulations (plain C, no allocation while it plays). Test: `cd tests && cc -O2 -o demo demo.c ../dsp/pocket.c -lm && ./demo`
- `src/PhoneLink.*` – the web server: the page, the WebSocket (audio as 16-bit frames, status, the phone's controls).
- `web/phone.html` – the phone's page.
- `tools/render` – the panel as a picture and the UI test (it plays a phone against the server).

MPL-2.0. The QR code generator is Nayuki's (MIT, `third_party/qrcodegen`).
