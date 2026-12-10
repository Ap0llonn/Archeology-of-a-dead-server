# Raw sound sources (sound polish)

All files below are the original downloads, unmodified. Every one is CC0 as stated on its page.
Downloaded 2026-12-10. Durations and formats from `afinfo` (ffmpeg/ffprobe not installed).

| File | Use | Page | Direct download | Author | Licence (as on page) | Original filename | Format | Duration |
|---|---|---|---|---|---|---|---|---|
| `Insistent.ogg` | Tension music drone | https://opengameart.org/content/insistent-background-loop | https://opengameart.org/sites/default/files/Insistent.ogg | yd | CC0 | Insistent.ogg | Ogg Vorbis, 2 ch, 44100 Hz | 128.69 s |
| `qubodup-edev.flac` | Hard drive activity | https://opengameart.org/content/electronic-device-loop | https://opengameart.org/sites/default/files/qubodup-edev.flac | qubodup | CC0 | qubodup-edev.flac | FLAC, 1 ch, 96000 Hz, 24-bit | 1.74 s |
| `fan_interval.wav` | Computer hum, candidate A (graphics card fan) | https://opengameart.org/content/defect-motor-loop | https://opengameart.org/sites/default/files/fan_interval.wav | qubodup | CC0 | fan_interval.wav | WAV PCM 16-bit, 2 ch, 44100 Hz | 3.01 s |
| `loop_generator_1.mp3` | Computer hum, candidate B (low motor, "could also be used for fans") | https://opengameart.org/content/generator-loop | https://opengameart.org/sites/default/files/loop_generator_1.mp3 | YCbCr | CC0 | loop_generator_1.mp3 | MP3, 1 ch, 44100 Hz | 5.49 s |
| `amb_fridge_loop_1.wav` | Computer hum, candidate C (fridge hum, very steady) | https://opengameart.org/content/fridge-loop-1 | https://opengameart.org/sites/default/files/amb_fridge_loop_1.wav | Kresiek The Furry | CC0 | amb_fridge_loop_1.wav | WAV PCM 16-bit, 2 ch, 22000 Hz | 9.20 s |
| `kenney_interfaceSounds/confirmation_001.ogg` | Computer beep candidate | https://opengameart.org/content/interface-sounds | https://opengameart.org/sites/default/files/kenney_interfaceSounds.zip | Kenney | CC0 | Audio/confirmation_001.ogg | Ogg Vorbis, 1 ch, 44100 Hz | 0.29 s |
| `kenney_interfaceSounds/question_002.ogg` | Computer beep candidate | same | same zip | Kenney | CC0 | Audio/question_002.ogg | Ogg Vorbis, 1 ch, 44100 Hz | 0.33 s |
| `kenney_interfaceSounds/question_004.ogg` | Computer beep candidate | same | same zip | Kenney | CC0 | Audio/question_004.ogg | Ogg Vorbis, 1 ch, 44100 Hz | 0.33 s |
| `kenney_interfaceSounds/select_005.ogg` | Computer beep candidate | same | same zip | Kenney | CC0 | Audio/select_005.ogg | Ogg Vorbis, 1 ch, 44100 Hz | 0.38 s (sound ~0.07 s) |
| `kenney_interfaceSounds/maximize_008.ogg` | Computer beep candidate | same | same zip | Kenney | CC0 | Audio/maximize_008.ogg | Ogg Vorbis, 1 ch, 44100 Hz | 0.23 s |
| `kenney_interfaceSounds/License.txt` | Licence file from the zip | same | same zip | Kenney | "License: (Creative Commons Zero, CC0)" | License.txt | text | n/a |

## Notes

- **Kenney pack:** this is Kenney's own upload of "Interface Sounds" (1.0) on OpenGameArt. kenney.nl lists the same pack as "CC0 License". The OGA page says crediting "Kenney.nl" is optional. Only the 5 files above were kept from the zip. The zip itself is not in the repo. Its other 95 sounds include `error_001`…`error_008` (could be used for a wrong-password sound) and `click_*` / `tick_*`.
- **Beep picks:** these are the lowest-pitched short tones in the pack. Rough dominant frequencies: maximize_008 ~330 Hz, question_004 ~470 Hz, question_002 ~700 Hz, confirmation_001 ~710 Hz, select_005 ~1.1 kHz blip.
- **Hum candidates:** all are short seamless loops, so none reaches 10 s, and the fridge loop is the closest. Level steadiness, measured as the standard deviation of 100 ms RMS: generator 0.5 dB, fridge 0.6 dB, GPU fan 1.4 dB, so the GPU fan has some audible variation. The fridge loop's author says it is "not the best quality", and it is 22 kHz.
- **Rejected because not CC0:** "Broken fan loop" (CC-BY 3.0), "Sci-Fi drone loop" (CC-BY 3.0), "Ambient spaceship hums" (CC-BY 3.0), "Ventilation" v1/v2 (CC-BY 3.0). Freesound was skipped because it needs a login.
- **Insistent.ogg:** the page describes it as "dark and quiet". Its level is about -56/-47 dB in the first ~8 s, so it fades in. It has periodic quieter dips near -36 dB, and its body sits around -21 to -25 dB RMS.
- **Not kept:** the sounds use only `loop_generator_1.mp3`, `qubodup-edev.flac`, `maximize_008.ogg` and `Insistent.ogg`. The other candidates above (`fan_interval.wav`, `amb_fridge_loop_1.wav`, `confirmation_001`, `question_002`, `question_004`, `select_005`) were deleted from `raw/`; their download links are in the table.
