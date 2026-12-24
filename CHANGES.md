# STR34M1X – changes

The newest first. Pull requests put their notes under "## Unreleased", each point on one line (the notes go into the
Discord post as they are; `[minor]` / `[major]` on a line for a bigger version step, `<!-- no-announce -->` for no
post), and leave VERSION alone. After the merge into main the release is made by itself (auto-release.yml): it
raises the version, renames "## Unreleased" to it, builds the downloads into the release, and the website and the
Discord post follow.

## Unreleased
- Windows: the open window needs less CPU while knobs move, by automation or MIDI. It looks the same as before. <!-- no-announce -->
- While you drag the window's corner the panel is only stretched, and drawn sharp again the moment you stop. <!-- no-announce -->

## 1.1
- Fix: knobs and the mouse wheel send the DAW one clean automation move each (no stuck touch, no jagged curve); trackpad scrolling no longer races; the phone remote keeps the order of quick moves. <!-- no-announce -->

## 1.0
- Version 1.0: version numbers are now the same scheme across all plugins. <!-- no-announce -->

## 0.3
- Windows: no longer needs the Visual C++ runtime installed – fixes the plugin not showing up in some DAWs (e.g. Ableton Live on Windows 10). <!-- no-announce -->

## 0.2.0
- New look: dark glass panel with glowing dot-matrix text, ring knobs and a lit loudness arc, the same style as C0PYC4T and HERZRASEN.

## 0.1.6
- HiDPI screens (Cubase on Windows at 150 % or 200 %): the window fits the screen, resize corner included <!-- no-announce -->

## 0.1.5
- Fixed: old hover-tip texts could stay on screen over the panel after the tip faded out (Windows, e.g. Studio One) until the window was resized. <!-- no-announce -->

## 0.1.4
<!-- no-announce -->
- Mac installer: the VST3 now goes into /Library/Audio/Plug-Ins/VST3/SWTDR34MZ (same as P0RT4L); an older copy right in VST3 is removed, so the DAW does not list it twice.

## 0.1.3
- Connects on the first go: the QR code now shows the address of the network card the computer really uses, not one of a virtual card (VirtualBox, VPN, Hyper-V ...) - no more pressing NET first.

## 0.1.2
- The phone connects at once: spare connections the phone's browser opens no longer hold up the page and the stream, so no more reconnecting 2–3 times.

## 0.1.1
- The phone no longer crackles: the plugin never skips audio for a phone that is a moment behind, and the phone keeps more in hand (0.25 s, growing by itself on a shaky WiFi).
- A dropout fades out and in instead of clicking.

## 0.1.0

- First version: your mix bus, live on your phone - scan the QR code, same WiFi, no app.
- Car check: connect the phone to the car's Bluetooth and hear the mix in the car while you mix.
- PLAYS ON: hear what Spotify, YouTube, Apple Music, TikTok and Instagram do to your loudness.
- Loudness meter (BS.1770: short-term, integrated, peak), BASS LOST and MONO LOSS ladders.
- Reference track: load it, level-matched to your mix, A/B from the plugin or the phone.
- SPEAKER SIM: a rough phone, laptop, earbuds or car on your monitors, for when no phone is at hand.
- Notes from the phone: tap BASS, VOCAL, HARSH ... while you listen, they land in the plugin at the song position.
