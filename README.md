# images

Pictures for [Kurz](https://kurz-lang.github.io/kurz/): open, change, draw and save them.

```
kurz install images
```

```
use images

photo := open_image("photo.jpg").resized(800)
photo.box(0, 0, photo.width, 40, "#00000080")
photo.save("small.png")
```

| Function | Does |
|---|---|
| `open_image(path)` | Opens a png, jpg, bmp or gif file |
| `new_image(width, height, color = "none")` | An empty picture, see-through or in one color |
| `image.save(path, quality = 90)` | Saves as png, jpg or bmp, by the end of the name |
| `image.dot(x, y, color)`, `.box(x, y, width, height, color)`, `.line(x1, y1, x2, y2, color)`, `.circle(x, y, radius, color)` | Draws |
| `image.draw(other, x, y)` | Puts another picture on it, mixed where that is see-through |
| `image.color(x, y)` | The color in one place, such as `"#ff8800"` |
| `image.resized(width, height, smooth = true)` | A new picture in another size; without a height, it fits |
| `image.cut(x, y, width, height)`, `.turned()`, `.mirrored()`, `.gray()` | New pictures |
| `image.width`, `image.height`, `image.pixels` | `pixels` has red, green, blue and how solid it is for each pixel, from 0 to 255 |

A color is `"#ff8800"`, `"#f80"`, `"#ff880080"` (half see-through) or a name such as `"orange"`.

It is made with [stb_image](https://github.com/nothings/stb) by Sean Barrett and others, which is in the public domain and included.
