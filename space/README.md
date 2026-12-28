# space

3D games and pictures for [Kurz](https://kurz-lang.github.io/kurz/): shapes with light and pictures on them, fog, an eye that walks around, and bodies that fall and stop at walls. It is built on [window](../window) and [images](../images), which come with it.

```
kurz install space
```

```
use space

window := open_window("Hello", 480, 270, scale = 2)
scene := new_scene(window, sky = "#87ceeb", far = 60)
ground := new_ground(100, 100, "#3a8f3a")
box := new_box(1, 1, 1, "orange")
eye := Eye(0, 1.7, 5)

while window.next():
    if window.is_held("up"): eye.walk(4 * window.seconds())
    if window.is_held("left"): eye.look(-90 * window.seconds())
    if window.is_held("right"): eye.look(90 * window.seconds())

    scene.start(eye)
    scene.draw(ground, 0, 0, 0)
    scene.draw(box, 0, 0.5, 0, turn = 30)
    window.write(8, 8, "Text goes on top")
```

`x` goes to the right, `y` up, and an eye that is not turned looks along `-z`. Angles are in degrees. [example.kurz](example.kurz) is a whole game: a maze with crystals, a ghost, a map, and the mouse to look around.

**What is seen**

| Function | Does |
|---|---|
| `new_scene(window, sky, far = 0)` | Shows 3D in a window. `far` is where fog hides everything; it also makes large worlds faster |
| `scene.start(eye)` | Starts a picture; after it, `scene.draw`, and last what the window draws, such as text |
| `scene.draw(shape, x, y, z, turn = 0, tilt = 0, roll = 0, size = 1)` | Draws a shape with its middle there |
| `scene.draw_card(card, x, y, z, size = 1)` | Draws one that always faces the eye, for trees, coins and enemies made of a picture |
| `scene.sun = (0.5, 1.0, 0.7)`, `scene.shade = 0.4` | The direction to the sun, and how light it is without it |
| `scene.place_of(x, y, z)` | Where that is in the window, and how far away, for names above players |

**Shapes**

| Function | Gives |
|---|---|
| `new_box(width, height, depth, color)`, `new_ball(size, color)` | |
| `new_ground(width, depth, color, each = 1)` | A flat ground; a picture is repeated for each part of this size |
| `new_card(image, width, height)` | A picture for `scene.draw_card` |
| `open_shape("house.obj", color, size = 1)` | A shape from an `.obj` file, which Blender and others save |
| `shape.wear(open_image("wall.png"))` | Puts a picture on a shape, and gives the shape |
| `maker := ShapeMaker()`, `maker.box(x, y, z, width, height, depth, color)`, `.square(a, b, c, d)`, `.triangle(a, b, c)`, `maker.shape()` | One shape of many parts, such as all walls of a level: much faster than drawing each |

**Moving**

| Function | Does |
|---|---|
| `Eye(x, y, z, turn = 0, tilt = 0, angle = 70)` | Where the player looks from |
| `eye.walk(forward, side)`, `eye.look(right, up)`, `eye.look_at(x, y, z)` | Steps, turns, and turns to a place |
| `window.hold_mouse()`, `window.mouse_moved_x()` | From window: the mouse looks around |
| `Block3D(x, y, z, width, height, depth)` | Something to stop at |
| `body := Body3D(x, y, z, width = 0.6, height = 1.8)`, `body.move_in(blocks, seconds)` | Moves by `body.speed_x`, `.speed_y` and `.speed_z`, and stops at the blocks; then `body.is_on_ground` and `body.is_at_wall`. Gravity is yours: `body.speed_y -= 20 * seconds` |

**Good to know**

- On Windows and Linux the graphics card draws, and without one, the processor. On a Mac the processor always draws: fine for simple worlds, slower for large ones. `scene.is_on_graphics_card()` tells which.
- Light comes from one sun. There are no shadows, no moving skeletons for figures, and no see-through glass; places of a picture are either there or not.
- Where the window draws something half see-through over the 3D picture, it is mixed with black.
