# STR34M1X – changes

The newest first. Pull requests put their notes under "## Unreleased", each point on one line (the notes go into the
Discord post as they are; `[minor]` / `[major]` on a line for a bigger version step, `<!-- no-announce -->` for no
post), and leave VERSION alone. After the merge into main the release is made by itself (auto-release.yml): it
raises the version, renames "## Unreleased" to it, builds the downloads into the release, and the website and the
Discord post follow.

## Unreleased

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
