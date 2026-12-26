/* The C side of the images package: opens and saves pictures with stb_image. A pixel is 4 bytes: red, green, blue and
   how solid it is. */
#define STB_IMAGE_IMPLEMENTATION
#define STB_IMAGE_WRITE_IMPLEMENTATION
#ifdef _WIN32
#define STBI_WINDOWS_UTF8
#define STBIW_WINDOWS_UTF8
#endif
#define STBI_NO_HDR
#define STBI_NO_LINEAR
#include "stb_image.h"
#include "stb_image_write.h"
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

static unsigned char *opened;
static int width, height;

/* "" if it worked. The pixels wait until kurz_images_take. */
const char *kurz_images_open(const char *path) {
    int parts;
    stbi_image_free(opened);
    opened = stbi_load(path, &width, &height, &parts, 4);
    return opened ? "" : stbi_failure_reason();
}

int64_t kurz_images_width(void) { return width; }
int64_t kurz_images_height(void) { return height; }

void kurz_images_take(uint8_t *pixels) {
    memcpy(pixels, opened, (size_t)width * (size_t)height * 4);
    stbi_image_free(opened);
    opened = NULL;
}

/* kind: 0 png, 1 jpg, 2 bmp */
int64_t kurz_images_save(const char *path, const uint8_t *pixels, int64_t w, int64_t h, int64_t kind, int64_t quality) {
    if (kind == 0) return stbi_write_png(path, (int)w, (int)h, 4, pixels, (int)w * 4);
    if (kind == 1) return stbi_write_jpg(path, (int)w, (int)h, 4, pixels, (int)quality);
    return stbi_write_bmp(path, (int)w, (int)h, 4, pixels);
}

/* Each new pixel is the average of the old ones that it covers, or the nearest ones mixed when the picture grows */
void kurz_images_resize(const uint8_t *from, int64_t w, int64_t h, uint8_t *to, int64_t new_w, int64_t new_h, bool smooth) {
    for (int64_t y = 0; y < new_h; y++)
        for (int64_t x = 0; x < new_w; x++) {
            uint8_t *out = to + (y * new_w + x) * 4;
            if (!smooth) {
                memcpy(out, from + ((y * h / new_h) * w + x * w / new_w) * 4, 4);
                continue;
            }
            double x1 = (double)x * w / new_w, x2 = (double)(x + 1) * w / new_w, y1 = (double)y * h / new_h, y2 = (double)(y + 1) * h / new_h;
            if (x2 - x1 < 1) x1 = (x1 + x2) / 2 - 0.5, x2 = x1 + 1;
            if (y2 - y1 < 1) y1 = (y1 + y2) / 2 - 0.5, y2 = y1 + 1;
            double sum[4] = {0}, all = 0;
            for (int64_t j = (int64_t)(y1 < 0 ? y1 - 1 : y1); j < y2; j++)
                for (int64_t i = (int64_t)(x1 < 0 ? x1 - 1 : x1); i < x2; i++) {
                    double part_x = (i + 1 < x2 ? i + 1 : x2) - (i > x1 ? i : x1), part_y = (j + 1 < y2 ? j + 1 : y2) - (j > y1 ? j : y1);
                    double part = part_x * part_y;
                    if (part_x <= 0 || part_y <= 0) continue;
                    int64_t a = i < 0 ? 0 : i >= w ? w - 1 : i, b = j < 0 ? 0 : j >= h ? h - 1 : j;
                    const uint8_t *pixel = from + (b * w + a) * 4;
                    double solid = pixel[3] * part;
                    for (int k = 0; k < 3; k++) sum[k] += pixel[k] * solid;
                    sum[3] += solid;
                    all += part;
                }
            for (int k = 0; k < 3; k++) out[k] = (uint8_t)(sum[3] > 0 ? sum[k] / sum[3] + 0.5 : 0);
            out[3] = (uint8_t)(sum[3] / all + 0.5);
        }
}

/* Puts a picture on another one, mixing where it is not solid */
void kurz_images_draw(uint8_t *to, int64_t w, int64_t h, const uint8_t *from, int64_t from_w, int64_t from_h, int64_t left, int64_t top) {
    for (int64_t y = top < 0 ? -top : 0; y < from_h && y + top < h; y++)
        for (int64_t x = left < 0 ? -left : 0; x < from_w && x + left < w; x++) {
            const uint8_t *a = from + (y * from_w + x) * 4;
            uint8_t *b = to + ((y + top) * w + x + left) * 4;
            int over = a[3], under = b[3] * (255 - over) / 255, solid = over + under;
            for (int k = 0; k < 3 && solid; k++) b[k] = (uint8_t)((a[k] * over + b[k] * under + solid / 2) / solid);
            b[3] = (uint8_t)solid;
        }
}
