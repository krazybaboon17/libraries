/* The C side of the space package: shapes made of triangles, seen from an eye, with light, pictures on them and fog.
   There are two ways to draw. The first uses the processor and works everywhere, also in tests. The second, in gpu.h,
   uses the graphics card, and is taken when the system has it. Both calculate the same.

   x goes to the right, y up, and an eye that is not turned looks along -z. */
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

/* What the window package gives */
extern uint32_t *kurz_window_picture(int *width, int *height, int *scale, bool *is_test);
extern void *kurz_window_system(int part);
extern int kurz_window_count(void);
extern void kurz_window_show_with(bool (*show)(void));

enum { PARTS = 11 };                       /* of a corner: place, direction, place in the picture, color */
#define CLOSEST 0.05f

typedef struct { float *corners; int count; bool is_closed; float reach; unsigned buffer; } Shape;
typedef struct { uint32_t *pixels; int width, height; unsigned name; } Picture;

static Shape *shapes;
static Picture *pictures;
static int shape_count, picture_count;
static float *depth;                       /* 1 / the distance, for each pixel */
static int depth_size;

static struct {
    float x, y, z, turn[3][3];             /* the eye: its place, and right, up and forward */
    float sharp;                           /* how far the picture is from the eye, in pixels */
    float sun[3], shade, mist;             /* mist: where the fog hides everything, or 0 */
    uint32_t sky;
} view;

typedef struct { float x, y, z, u, v, r, g, b; } Corner;       /* seen from the eye: z is the distance */

static bool uses_gpu;
#include "gpu.h"

int64_t kurz_space_shape(const double *values, int64_t count, bool is_closed) {
    Shape shape = {malloc((size_t)count * sizeof(float) + 1), (int)(count / PARTS), is_closed, 0, 0};
    Shape *more = realloc(shapes, (size_t)(shape_count + 1) * sizeof *shapes);
    if (more) shapes = more;
    if (!more || !shape.corners) {
        free(shape.corners);
        return -1;
    }
    for (int64_t i = 0; i < count; i++) shape.corners[i] = (float)values[i];
    for (int i = 0; i < shape.count; i++) {
        const float *c = shape.corners + i * PARTS;
        float reach = sqrtf(c[0] * c[0] + c[1] * c[1] + c[2] * c[2]);
        if (reach > shape.reach) shape.reach = reach;
    }
    shapes[shape_count] = shape;
    return shape_count++;
}

/* The place of a shape that is not needed any more stays, empty */
void kurz_space_forget(int64_t number) {
    if (number < 0 || number >= shape_count) return;
    if (uses_gpu) gpu_forget(&shapes[number]);
    free(shapes[number].corners);
    memset(&shapes[number], 0, sizeof *shapes);
}

int64_t kurz_space_picture(const uint8_t *from, int64_t width, int64_t height) {
    Picture picture = {malloc((size_t)(width * height) * 4), (int)width, (int)height, 0};
    Picture *more = realloc(pictures, (size_t)(picture_count + 1) * sizeof *pictures);
    if (more) pictures = more;
    if (!more || !picture.pixels) {
        free(picture.pixels);
        return -1;
    }
    for (int64_t i = 0; i < width * height; i++)
        picture.pixels[i] = (uint32_t)from[i * 4 + 3] << 24 | (uint32_t)from[i * 4] << 16 | (uint32_t)from[i * 4 + 1] << 8 | from[i * 4 + 2];
    pictures[picture_count] = picture;
    return picture_count++;
}

/* Turned around y, then x, then z, in degrees */
static void turned(double turn, double tilt, double roll, float m[3][3]) {
    double r = 3.14159265358979323846 / 180, a = turn * r, b = tilt * r, c = roll * r;
    double ca = cos(a), sa = sin(a), cb = cos(b), sb = sin(b), cc = cos(c), sc = sin(c);
    /* the columns are where x, y and z go */
    m[0][0] = (float)(ca * cc + sa * sb * sc), m[0][1] = (float)(-ca * sc + sa * sb * cc), m[0][2] = (float)(sa * cb);
    m[1][0] = (float)(cb * sc), m[1][1] = (float)(cb * cc), m[1][2] = (float)-sb;
    m[2][0] = (float)(-sa * cc + ca * sb * sc), m[2][1] = (float)(sa * sc + ca * sb * cc), m[2][2] = (float)(ca * cb);
}

/* A new picture. "" if it worked, otherwise why not */
const char *kurz_space_start(double x, double y, double z, double turn, double tilt, double roll, double angle, int64_t sky, double sun_x, double sun_y, double sun_z, double shade, double mist, bool wants_gpu) {
    int width, height, scale;
    bool is_test;
    uint32_t *pixels = kurz_window_picture(&width, &height, &scale, &is_test);
    if (!pixels) return "open a window first";
    float m[3][3];
    turned(-turn, tilt, roll, m);
    view.x = (float)x, view.y = (float)y, view.z = (float)z;
    for (int i = 0; i < 3; i++) {
        view.turn[0][i] = m[i][0];
        view.turn[1][i] = m[i][1];
        view.turn[2][i] = -m[i][2];
    }
    view.sharp = (float)(height / 2.0 / tan(angle * 3.14159265358979323846 / 360));
    double long_ = sqrt(sun_x * sun_x + sun_y * sun_y + sun_z * sun_z);
    view.sun[0] = (float)(sun_x / long_), view.sun[1] = (float)(sun_y / long_), view.sun[2] = (float)(sun_z / long_);
    view.shade = (float)shade, view.mist = (float)mist, view.sky = (uint32_t)sky;
    uses_gpu = wants_gpu && !is_test && gpu_start(width, height, scale);
    if (uses_gpu) {
        for (int i = 0; i < width * height; i++) pixels[i] = 0xff000000;      /* see-through: the shapes are below */
        return "";
    }
    if (depth_size != width * height) {
        free(depth);
        depth = malloc((size_t)(width * height) * sizeof *depth);
        depth_size = depth ? width * height : 0;
        if (!depth) return "there is not enough memory";
    }
    for (int i = 0; i < width * height; i++) {
        pixels[i] = view.sky;
        depth[i] = 0;
    }
    return "";
}

bool kurz_space_uses_gpu(void) { return uses_gpu; }

static inline int part(float value) { return value <= 0 ? 0 : value >= 255 ? 255 : (int)(value + 0.5f); }

static void triangle(const Corner *a, const Corner *b, const Corner *c, const Picture *picture, uint32_t *pixels, int width, int height) {
    const Corner *corner[3] = {a, b, c};
    double x[3], y[3], near_[3];
    for (int i = 0; i < 3; i++) {
        near_[i] = 1 / (double)corner[i]->z;
        x[i] = width / 2.0 + corner[i]->x * (double)view.sharp * near_[i];
        y[i] = height / 2.0 - corner[i]->y * (double)view.sharp * near_[i];
    }
    double area = (x[1] - x[0]) * (y[2] - y[0]) - (x[2] - x[0]) * (y[1] - y[0]);
    if (fabs(area) < 1e-9) return;
    double low = fmin(y[0], fmin(y[1], y[2])), high = fmax(y[0], fmax(y[1], y[2]));
    if (high < 0 || low > height) return;
    int top = low < 0 ? 0 : (int)low, bottom = high >= height ? height - 1 : (int)high;
    /* How much of each corner a pixel has: w = down * y + across * x + start */
    double across[3], down[3], start[3];
    for (int i = 0; i < 3; i++) {
        int j = (i + 1) % 3, k = (i + 2) % 3;
        across[i] = (y[j] - y[k]) / area;
        down[i] = (x[k] - x[j]) / area;
        start[i] = (x[j] * y[k] - x[k] * y[j]) / area;
    }
    for (int row = top; row <= bottom; row++) {
        double left = 0, right = width - 1, w[3];
        for (int i = 0; i < 3; i++) {
            w[i] = down[i] * (row + 0.5) + across[i] * 0.5 + start[i];
            if (across[i] > 0) left = fmax(left, ceil(-w[i] / across[i] - 1e-9));
            else if (across[i] < 0) right = fmin(right, floor(-w[i] / across[i] + 1e-9));
            else if (w[i] < 0) right = -1;
        }
        if (!(left <= right)) continue;
        int first = (int)left, last = (int)right;
        float *deep = depth + (size_t)row * (size_t)width;
        uint32_t *line = pixels + (size_t)row * (size_t)width;
        /* What changes evenly on the screen is everything divided by the distance */
        float p[3], step[3];
        for (int i = 0; i < 3; i++) {
            p[i] = (float)((w[i] + across[i] * first) * near_[i]);
            step[i] = (float)(across[i] * near_[i]);
        }
        for (int i = first; i <= last; i++, p[0] += step[0], p[1] += step[1], p[2] += step[2]) {
            float nearness = p[0] + p[1] + p[2];
            if (nearness <= deep[i]) continue;
            float z = 1 / nearness, red = (p[0] * a->r + p[1] * b->r + p[2] * c->r) * z, green = (p[0] * a->g + p[1] * b->g + p[2] * c->g) * z;
            float blue = (p[0] * a->b + p[1] * b->b + p[2] * c->b) * z;
            if (picture) {
                float u = (p[0] * a->u + p[1] * b->u + p[2] * c->u) * z, v = (p[0] * a->v + p[1] * b->v + p[2] * c->v) * z;
                int column = (int)((u - floorf(u)) * (float)picture->width), line_ = (int)((v - floorf(v)) * (float)picture->height);
                if (column >= picture->width) column = picture->width - 1;
                if (line_ >= picture->height) line_ = picture->height - 1;
                uint32_t dot = picture->pixels[line_ * picture->width + column];
                if (dot >> 24 < 128) continue;
                red *= (float)(dot >> 16 & 255) / 255, green *= (float)(dot >> 8 & 255) / 255, blue *= (float)(dot & 255) / 255;
            }
            if (view.mist > 0) {
                float fog = (z / view.mist - 0.5f) * 2;
                fog = fog < 0 ? 0 : fog > 1 ? 1 : fog;
                red += ((float)(view.sky >> 16 & 255) - red) * fog, green += ((float)(view.sky >> 8 & 255) - green) * fog;
                blue += ((float)(view.sky & 255) - blue) * fog;
            }
            deep[i] = nearness;
            line[i] = (uint32_t)(part(red) << 16 | part(green) << 8 | part(blue));
        }
    }
}

/* The place between two corners that is just in front of the eye */
static Corner cut(const Corner *a, const Corner *b) {
    float t = (CLOSEST - a->z) / (b->z - a->z);
    Corner c = {a->x + (b->x - a->x) * t, a->y + (b->y - a->y) * t, CLOSEST, a->u + (b->u - a->u) * t, a->v + (b->v - a->v) * t,
        a->r + (b->r - a->r) * t, a->g + (b->g - a->g) * t, a->b + (b->b - a->b) * t};
    return c;
}

/* Draws a shape. is_flat: it always faces the eye, and the light does not change it */
void kurz_space_draw(int64_t number, int64_t picture_number, double x, double y, double z, double turn, double tilt, double roll, double size, bool is_flat) {
    if (number < 0 || number >= shape_count || !shapes[number].count) return;
    const Shape *shape = &shapes[number];
    const Picture *picture = picture_number >= 0 && picture_number < picture_count ? &pictures[picture_number] : NULL;
    int width, height, scale;
    bool is_test;
    uint32_t *pixels = kurz_window_picture(&width, &height, &scale, &is_test);
    if (!pixels) return;
    float place[3] = {(float)x - view.x, (float)y - view.y, (float)z - view.z}, middle[3];
    for (int i = 0; i < 3; i++) middle[i] = view.turn[i][0] * place[0] + view.turn[i][1] * place[1] + view.turn[i][2] * place[2];
    /* Behind the eye, beside what it sees, or in the fog */
    float reach = shape->reach * (float)fabs(size);
    if (middle[2] + reach < CLOSEST || (view.mist > 0 && middle[2] - reach > view.mist)) return;
    float side = (float)width / 2 / view.sharp, over = (float)height / 2 / view.sharp;
    if (fabsf(middle[0]) - reach * sqrtf(1 + side * side) > middle[2] * side || fabsf(middle[1]) - reach * sqrtf(1 + over * over) > middle[2] * over) return;
    float m[3][3], both[3][3];
    if (is_flat)
        for (int i = 0; i < 3; i++)        /* right, up and against the eye */
            m[i][0] = view.turn[0][i], m[i][1] = view.turn[1][i], m[i][2] = -view.turn[2][i];
    else turned(turn, tilt, roll, m);
    for (int i = 0; i < 3; i++)
        for (int j = 0; j < 3; j++) both[i][j] = (view.turn[i][0] * m[0][j] + view.turn[i][1] * m[1][j] + view.turn[i][2] * m[2][j]) * (float)size;
    if (uses_gpu) {
        gpu_draw((Shape *)shape, (Picture *)picture, middle, both, m, is_flat);
        return;
    }
    if (!depth || depth_size != width * height) return;
    for (int i = 0; i + 2 < shape->count; i += 3) {
        Corner corner[3], kept[4];
        int behind = 0, count = 0;
        for (int j = 0; j < 3; j++) {
            const float *c = shape->corners + (i + j) * PARTS;
            Corner *to = &corner[j];
            to->x = both[0][0] * c[0] + both[0][1] * c[1] + both[0][2] * c[2] + middle[0];
            to->y = both[1][0] * c[0] + both[1][1] * c[1] + both[1][2] * c[2] + middle[1];
            to->z = both[2][0] * c[0] + both[2][1] * c[1] + both[2][2] * c[2] + middle[2];
            behind += to->z < CLOSEST;
        }
        if (behind == 3) continue;
        if (shape->is_closed) {
            /* The back of a closed shape is never seen */
            const Corner *a = &corner[0], *b = &corner[1], *c = &corner[2];
            float ux = b->x - a->x, uy = b->y - a->y, uz = b->z - a->z, vx = c->x - a->x, vy = c->y - a->y, vz = c->z - a->z;
            if ((uy * vz - uz * vy) * a->x + (uz * vx - ux * vz) * a->y + (ux * vy - uy * vx) * a->z <= 0) continue;
        }
        for (int j = 0; j < 3; j++) {
            const float *c = shape->corners + (i + j) * PARTS;
            float light = 1;
            if (!is_flat) {
                light = 0;
                for (int k = 0; k < 3; k++) light += (m[k][0] * c[3] + m[k][1] * c[4] + m[k][2] * c[5]) * view.sun[k];
                light = view.shade + (1 - view.shade) * (light > 0 ? light : 0);
            }
            corner[j].u = c[6], corner[j].v = c[7];
            corner[j].r = c[8] * light, corner[j].g = c[9] * light, corner[j].b = c[10] * light;
        }
        if (!behind) {
            triangle(&corner[0], &corner[1], &corner[2], picture, pixels, width, height);
            continue;
        }
        for (int j = 0; j < 3; j++) {
            const Corner *here = &corner[j], *next = &corner[(j + 1) % 3];
            if (here->z >= CLOSEST) kept[count++] = *here;
            if ((here->z >= CLOSEST) != (next->z >= CLOSEST)) kept[count++] = cut(here, next);
        }
        for (int j = 1; j + 1 < count; j++) triangle(&kept[0], &kept[j], &kept[j + 1], picture, pixels, width, height);
    }
}

/* Where a place is in the window, for names above players: part 0 and 1 are x and y, 2 the distance, less than 0 behind */
double kurz_space_seen(double x, double y, double z, int64_t which) {
    int width, height, scale;
    bool is_test;
    if (!kurz_window_picture(&width, &height, &scale, &is_test)) return 0;
    double place[3] = {x - view.x, y - view.y, z - view.z}, seen[3];
    for (int i = 0; i < 3; i++) seen[i] = view.turn[i][0] * place[0] + view.turn[i][1] * place[1] + view.turn[i][2] * place[2];
    if (which == 2) return seen[2];
    if (fabs(seen[2]) < 1e-6) return -1;
    return which ? height / 2.0 - seen[1] * view.sharp / seen[2] : width / 2.0 + seen[0] * view.sharp / seen[2];
}

double kurz_space_angle(double up, double right) { return atan2(up, right) * 180 / 3.14159265358979323846; }
