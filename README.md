# window

A window for games, drawings and emulators in [Kurz](https://kurz-lang.github.io/kurz/), on Windows, macOS and Linux.

```
kurz install window
```

```
use window

window := open_window("Hello", 200, 150, scale = 3)
x := 100.0
while window.next():
    if window.is_held("left"): x -= 100 * window.seconds()
    if window.is_held("right"): x += 100 * window.seconds()
    window.clear("#14141f")
    window.circle(x, 75, 10, "orange")
    window.write(4, 4, "use the arrows")
```

[Build a small game](https://kurz-lang.github.io/kurz/game.html) goes through a whole game step by step. [example.kurz](example.kurz) and [catch.kurz](catch.kurz) are two to play.

| Function | Does |
|---|---|
| `open_window(title, width, height, scale = 1, pictures_a_second = 60)` | Opens a window; with `scale = 3`, each pixel is 3 wide and high |
| `window.next()` | Shows what was drawn and waits for the next picture; false when the window is closed |
| `window.seconds()` | How long the last picture took, so that things move as fast on every computer |
| `window.clear(color)`, `.dot(x, y, color)`, `.box(x, y, width, height, color)`, `.line(x1, y1, x2, y2, color)`, `.circle(x, y, radius, color)` | Draws |
| `window.write(x, y, text, color, size = 1)` | Letters of 8 by 8 pixels, times `size` |
| `window.draw(pixels, width, x, y, size = 1)` | A picture as a list with red, green, blue and how solid it is for each pixel, such as `image.pixels` of the package [images](https://github.com/kurz-lang/kurz-images) or the screen of an emulator |
| `window.is_held("left")`, `window.was_pressed("space")` | Keys, by the names of the terminal library; the mouse is `"click"` and `"right_click"` |
| `window.mouse_x()`, `window.mouse_y()` | Where the mouse is |
| `window.close()` | Closes it |

A color is `"#ff8800"`, `"#f80"` or a name such as `"orange"`.

## What it needs

- **Windows:** nothing.
- **macOS:** nothing for `kurz run`; for `kurz build`, the command line tools of Apple (`xcode-select --install`).
- **Linux:** the headers of X11, such as `sudo apt install libx11-dev`.

## Tests

After `test_window()`, windows are not shown. `press("left")`, `release("left")` and `move_mouse(x, y)` play, and `window.color(x, y)` looks at the picture.

The letters are from [font8x8](https://github.com/dhepper/font8x8) by Daniel Hepper (public domain). The idea of the C side is from [fenster](https://github.com/zserge/fenster) by Serge Zaitsev (MIT).
