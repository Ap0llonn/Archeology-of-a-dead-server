# Sound polish credits

All four sources are CC0 (https://creativecommons.org/publicdomain/zero/1.0/), downloaded 2026-12-10.
Credit is optional. The untouched downloads are kept in `raw/` (see `raw/SOURCES.md`), and
`make_sounds.py` rebuilds the three WAVs from them (16-bit PCM, 48 kHz).

| Sound | Source page | Author | Original file | What was done |
|---|---|---|---|---|
| S_ComputerHum | "Generator Loop", https://opengameart.org/content/generator-loop | YCbCr | loop_generator_1.mp3 | Its ends joined with a 50 ms equal-power crossfade (the decoded mp3 jumped there), played twice for a 10.8 s seamless loop, 60 Hz high-pass and 4 kHz low-pass so it reads as a muffled PC fan, peak -12 dBFS, mono |
| S_ComputerLogin | "Interface Sounds", https://opengameart.org/content/interface-sounds | Kenney (www.kenney.nl) | Audio/maximize_008.ogg (kenney_interfaceSounds.zip) | The 330 Hz tone at 0 s, peak -14 dBFS |
| S_ComputerLogin | "Electronic Device Loop", https://opengameart.org/content/electronic-device-loop | qubodup | qubodup-edev.flac | First 1.1 s as hard-drive chatter, starting at 0.12 s, peak -12 dBFS, 5 ms fade in, 150 ms fade out; with the tone above, 1.3 s mono |
| S_TensionDrone | "Insistent (background loop)", https://opengameart.org/content/insistent-background-loop | yd | Insistent.ogg | Cut from 10 s (after its fade-in) to 122 s (before its fade-out), last 3 s crossfaded equal-power into the first 3 s for a seamless 109 s loop, peak -3 dBFS, stereo |
