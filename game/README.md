# game

What most 2D games need, for [Kurz](https://kurz-lang.github.io/kurz/): sprites with animations, levels made of blocks with walls, platforms and slopes, a camera that follows the player, enemies that find their way, sparks, menus, and an editor for levels. It is built on [window](../window) and [images](../images), which come with it.

```
kurz install game
```

```
use game

window := open_window("Hop", 160, 96, scale = 5)
block := picture_of(new_image(16, 16, "green"))
level := new_level("""
          
     o    
    ---   
p       ##
##########
""", {"#" = block, "-" = block}, platforms = "-")

(x, y) := level.take("p")[0]
hero := new_sprite([picture_of(new_image(12, 14, "orange"))], x, y)
coins := level.take("o").map(place => new_sprite([picture_of(new_image(6, 6, "yellow"))], place[0], place[1]))
camera := Camera()

while window.next():
    hero.speed_x = 0
    if window.is_held("left"): hero.speed_x = -80
    if window.is_held("right"): hero.speed_x = 80
    if window.was_pressed("up") and hero.is_on_ground: hero.speed_y = -260
    hero.speed_y += 800 * window.seconds()
    hero.move_in(level, window.seconds())
    coins = coins.where(not it.touches(hero))

    camera.follow(hero, level, window)
    window.clear("#101830")
    level.draw(window, camera)
    for coin in coins: coin.draw(window, camera)
    hero.draw(window, camera)
```

[example.kurz](example.kurz) is a whole game: a fox, coins, slimes to jump on, a level wider than the window, and a flag at the end. It needs no picture files.

**Pictures**

| Function | Gives |
|---|---|
| `open_picture("tree.png")` | A picture from a file |
| `open_sheet("hero.png", 16, 16)` | All pictures of a file that holds several of this size, row by row: `sheet[4..7]` |
| `pixel_art("""...""", {r = "red"})` | A picture drawn with letters; each has a color, and others are see-through |
| `picture_of(image)` | A picture from an `Image` of the library images, such as `new_image(16, 16, "green")` |
| `picture.draw(window, x, y, mirrored = false, size = 1)` | Draws it |

**Sprites**

| Function or field | Does |
|---|---|
| `new_sprite(pictures, x, y, pictures_a_second = 8)` | Something in the game; several pictures are shown one after the other |
| `sprite.x`, `.y`, `.speed_x`, `.speed_y` | Its upper left corner in pixels, and its speed in pixels a second; down is more |
| `sprite.width`, `.height` | The size of what can touch; make it less than the picture if that feels fairer |
| `sprite.move(seconds)` | Moves by its speed, through everything |
| `sprite.move_in(level, seconds)` | Moves and stops at walls; then `sprite.is_on_ground` and `sprite.is_at_wall` say what it met |
| `sprite.walk(way, speed, seconds)` | Goes along a way from `level.path`; whether it is still on its way |
| `sprite.touches(other)`, `sprite.has(x, y)` | Whether two sprites touch, and whether a place, such as the mouse, is in it |
| `sprite.add_animation("run", sheet[4..7], 10)`, `sprite.play("run")` | Animations by name; `play` can be called for every picture of the game. The one from `new_sprite` is `"normal"` |
| `sprite.add_animation("fall", pictures, loops = false)`, `sprite.is_over()` | An animation that stops at its last picture, and whether it has |
| `sprite.faces_left = true` | Draws it mirrored |
| `sprite.draw(window, camera)` | Draws it; without a camera, `x` and `y` are places in the window |

**Levels**

| Function | Does |
|---|---|
| `new_level(drawing, pictures, size = 16, solid = "#", platforms = "", slopes = "")` | A level drawn with letters. `solid` are the letters that stop sprites, `platforms` those that stop them only from above, and `slopes` two letters: up to the right, and down to the right, such as `"/\\"` |
| `level.take("o")` | The places of a letter as `(x, y)`, and empties them: for coins, enemies and the start |
| `level.at(x, y)`, `level.change(x, y, "#")` | Reads and changes the block at a place in pixels, for doors, or a floor that breaks |
| `level.path(from_x, from_y, to_x, to_y)` | The shortest way around the solid blocks, for a world seen from above. Ask again when the goal has moved, a few times a second |
| `level.width`, `level.height`, `level.draw(window, camera)` | |

The left and right ends of a level are walls. Above and below there is nothing, so whoever falls into a gap has `sprite.y > level.height`.

**Camera**

`camera := Camera()`, then `camera.follow(hero, level, window)` for each picture keeps the hero in the middle and shows nothing outside of the level. Without `follow`, `camera.x` and `camera.y` are yours to set.

**Sparks and menus**

| Function | Does |
|---|---|
| `sparks := Particles()`, `sparks.burst(x, y, 20, "orange")` | Throws small boxes in every direction. For each picture: `sparks.move(seconds, gravity)` and `sparks.draw(window, camera)` |
| `menu := GameMenu("Fox", ["Play", "Quit"])` | A list to choose from with the arrows, a gamepad or the mouse |
| `menu.choose(window)`, `menu.draw(window)` | For each picture: the number of what was chosen, or -1 |
| `GameButton("Start", 10, 10, 60, 14)` | A button with `.is_clicked(window)` and `.draw(window)` |
| `write_middle(window, "Game over", 0, window.width, 40)` | Text in the middle |

**The level editor**

```
kurz run packages/game/editor.kurz level.txt
```

Click draws, a right click empties, and a click on the letters at the bottom takes another one. The arrows move over a large level, `z` takes the last change back, and `s` saves; closing the window saves too. In the game: `new_level(read("level.txt"), pictures)`.

For music and sounds, add [sound](../sound).
