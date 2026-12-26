# sound

Sound for [Kurz](https://kurz-lang.github.io/kurz/) on Windows, macOS and Linux: files, tones, and samples that the program makes itself. Everything plays while the program goes on.

```
kurz install sound
```

```
use sound

ignored := play_sound("jump.wav")
music := play_sound("theme.mp3", loop = true, volume = 0.5)
beep := play_tone(440, 0.2)
wait_for_sounds()
music.stop()
```

| Function | Does |
|---|---|
| `play_sound(path, loop = false, volume = 1)` | Plays a wav, mp3 or flac file |
| `play_tone(pitch, seconds, volume = 1, wave = "sine")` | Plays a tone; a wave is `"sine"`, `"square"`, `"triangle"` or `"saw"` |
| `sound.stop()`, `sound.is_playing()`, `sound.set_volume(0.5)` | For what these two give back |
| `play_samples(samples, rate = 44100, channels = 1)` | Plays numbers from -1 to 1, right after those that still wait |
| `seconds_waiting()` | How many seconds of samples still wait |
| `wait_for_sounds()` | Waits until everything has been heard, except for loops; the end of the program also ends its sounds |

## Emulators and synthesizers

Give a little at a time, and give more before it runs out:

```
while true:
    run_one_frame()
    while seconds_waiting() < 0.05: play_samples(next_samples())
```

## Tests

`test_sound()` turns the speakers off, and `heard(0.1)` gives the samples of the next 0.1 seconds.

## Good to know

- The first run translates the C code, which takes up to a minute. After that, programs start as fast as others.
- On a computer without speakers, everything goes on silently.
- It is made with [miniaudio](https://miniaud.io) by David Reid, which is free for any use (public domain or MIT-0) and is included as `miniaudio.h`.
