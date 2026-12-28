/* Drawing with the graphics card, through OpenGL 2, which Windows and Linux find when the program runs. Without it, and on
   a Mac, the processor draws. */
#if defined(__APPLE__) || defined(__wasm__)
static bool gpu_start(int width, int height, int scale) { (void)width, (void)height, (void)scale; return false; }
static void gpu_forget(Shape *shape) { (void)shape; }
static void gpu_draw(Shape *shape, Picture *picture, float middle[3], float both[3][3], float m[3][3], bool is_flat) { (void)shape, (void)picture, (void)middle, (void)both, (void)m, (void)is_flat; }
bool kurz_space_read(void) { return false; }
#else
#include <stddef.h>
#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#define GL_CALL __stdcall
#else
#include <dlfcn.h>
#define GL_CALL
#endif

enum {
    GL_TRIANGLES = 4, GL_LEQUAL = 0x203, GL_CULL_FACE = 0xb44, GL_DEPTH_TEST = 0xb71, GL_UNPACK_ALIGNMENT = 0xcf5, GL_TEXTURE_2D = 0xde1, GL_UNSIGNED_BYTE = 0x1401, GL_FLOAT = 0x1406,
    GL_NEAREST = 0x2600, GL_NEAREST_MIPMAP_LINEAR = 0x2702, GL_TEXTURE_MAG = 0x2800, GL_TEXTURE_MIN = 0x2801, GL_WRAP_S = 0x2802, GL_WRAP_T = 0x2803,
    GL_CLAMP_TO_EDGE = 0x812f, GL_BGRA = 0x80e1, GL_RGBA8 = 0x8058, GL_ARRAY_BUFFER = 0x8892, GL_STATIC_DRAW = 0x88e4, GL_STREAM_DRAW = 0x88e0,
    GL_FRAGMENT_SHADER = 0x8b30, GL_VERTEX_SHADER = 0x8b31, GL_LINK_STATUS = 0x8b82, GL_CW = 0x900, GL_COLOR_DEPTH = 0x4100
};

#define GL_FUNCTIONS \
    F(void, Viewport, (int, int, int, int)) F(void, ClearColor, (float, float, float, float)) F(void, Clear, (unsigned)) F(void, Enable, (unsigned)) F(void, Disable, (unsigned)) \
    F(void, DepthFunc, (unsigned)) F(void, FrontFace, (unsigned)) F(void, GenTextures, (int, unsigned *)) F(void, BindTexture, (unsigned, unsigned)) F(void, TexParameteri, (unsigned, unsigned, int)) \
    F(void, TexImage2D, (unsigned, int, int, int, int, int, unsigned, unsigned, const void *)) F(void, DrawArrays, (unsigned, int, int)) F(void, PixelStorei, (unsigned, int)) \
    F(void, ReadPixels, (int, int, int, int, unsigned, unsigned, void *)) F(unsigned, CreateShader, (unsigned)) F(void, ShaderSource, (unsigned, int, const char *const *, const int *)) \
    F(void, CompileShader, (unsigned)) F(unsigned, CreateProgram, (void)) F(void, AttachShader, (unsigned, unsigned)) F(void, BindAttribLocation, (unsigned, unsigned, const char *)) \
    F(void, LinkProgram, (unsigned)) F(void, GetProgramiv, (unsigned, unsigned, int *)) F(void, UseProgram, (unsigned)) F(int, GetUniformLocation, (unsigned, const char *)) \
    F(void, Uniform1f, (int, float)) F(void, Uniform3f, (int, float, float, float)) F(void, UniformMatrix3fv, (int, int, unsigned char, const float *)) F(void, GenBuffers, (int, unsigned *)) \
    F(void, BindBuffer, (unsigned, unsigned)) F(void, BufferData, (unsigned, ptrdiff_t, const void *, unsigned)) F(void, DeleteBuffers, (int, const unsigned *)) \
    F(void, EnableVertexAttribArray, (unsigned)) F(void, VertexAttribPointer, (unsigned, int, unsigned, unsigned char, int, const void *))
#define F(result, name, inputs) static result (GL_CALL *gl##name) inputs;
GL_FUNCTIONS
F(void, GenerateMipmap, (unsigned))
#undef F

static struct {
    bool is_impossible, is_open;
    void *window;
    int number;                                             /* which window it is */
    unsigned shapes, flat, screen, corners;                 /* the two programs, the picture of the window, and its corners */
    int both, middle, turn, sun, shade, is_flat, size, sky, mist, has_picture;
    int width, height, scale;
} gpu;

#if defined(_WIN32)
static HDC gpu_place;
static HGLRC gpu_context;

static void *gl_function(HMODULE library, void *(WINAPI *find)(const char *), const char *name) {
    void *found = find(name);
    if (!found || (uintptr_t)found <= 3 || found == (void *)(intptr_t)-1) found = (void *)GetProcAddress(library, name);
    return found;
}

static void close_context(void) {
    HMODULE library = GetModuleHandleA("opengl32.dll");
    BOOL (WINAPI *make)(HDC, HGLRC) = (BOOL (WINAPI *)(HDC, HGLRC))(void *)GetProcAddress(library, "wglMakeCurrent");
    BOOL (WINAPI *drop)(HGLRC) = (BOOL (WINAPI *)(HGLRC))(void *)GetProcAddress(library, "wglDeleteContext");
    make(NULL, NULL);
    drop(gpu_context);
    gpu_context = NULL;
}

static bool open_context(void) {
    static HMODULE library;
    if (!library) library = LoadLibraryA("opengl32.dll");
    if (!library) return false;
    HGLRC (WINAPI *create)(HDC) = (HGLRC (WINAPI *)(HDC))(void *)GetProcAddress(library, "wglCreateContext");
    BOOL (WINAPI *make)(HDC, HGLRC) = (BOOL (WINAPI *)(HDC, HGLRC))(void *)GetProcAddress(library, "wglMakeCurrent");
    void *(WINAPI *find)(const char *) = (void *(WINAPI *)(const char *))(void *)GetProcAddress(library, "wglGetProcAddress");
    if (!create || !make || !find) return false;
    if (gpu_context) close_context();                       /* older versions of the package window do not say that they close it */
    gpu_place = GetDC(gpu.window);
    PIXELFORMATDESCRIPTOR wish = {0};
    wish.nSize = sizeof wish;
    wish.nVersion = 1;
    wish.dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER;
    wish.cColorBits = 24;
    wish.cDepthBits = 24;
    int kind = ChoosePixelFormat(gpu_place, &wish);
    if (!kind || !SetPixelFormat(gpu_place, kind, &wish) || !(gpu_context = create(gpu_place)) || !make(gpu_place, gpu_context)) return false;
#define F(result, name, inputs) *(void **)&gl##name = gl_function(library, find, "gl" #name);
    GL_FUNCTIONS
    F(void, GenerateMipmap, (unsigned))
#undef F
    BOOL (WINAPI *swap_each)(int) = (BOOL (WINAPI *)(int))find("wglSwapIntervalEXT");
    if (swap_each) swap_each(0);                            /* the window waits already */
    return true;
}
static void show_buffer(void) { SwapBuffers(gpu_place); }
#else
/* Linux: what is needed of GLX, declared here so that its headers are not needed */
static void *gpu_display, *gpu_context;
static void (*glx_swap)(void *, unsigned long);

extern unsigned long XVisualIDFromVisual(void *);
extern void *XDefaultVisual(void *, int);
extern int XDefaultScreen(void *);
extern void *XGetVisualInfo(void *, long, void *, int *);
extern int XFree(void *);

static bool open_context(void) {
    static void *library;
    if (!library) library = dlopen("libGL.so.1", RTLD_NOW | RTLD_GLOBAL);
    if (!library) return false;
    void *(*create)(void *, void *, void *, int) = (void *(*)(void *, void *, void *, int))dlsym(library, "glXCreateContext");
    int (*make)(void *, unsigned long, void *) = (int (*)(void *, unsigned long, void *))dlsym(library, "glXMakeCurrent");
    int (*config)(void *, void *, int, int *) = (int (*)(void *, void *, int, int *))dlsym(library, "glXGetConfig");
    void *(*find)(const char *) = (void *(*)(const char *))dlsym(library, "glXGetProcAddressARB");
    int (*is_there)(void *, int *, int *) = (int (*)(void *, int *, int *))dlsym(library, "glXQueryExtension");
    glx_swap = (void (*)(void *, unsigned long))dlsym(library, "glXSwapBuffers");
    if (!create || !make || !config || !find || !is_there || !glx_swap) return false;
    gpu_display = kurz_window_system(0);
    if (!is_there(gpu_display, NULL, NULL)) return false;
    /* The window has the usual kind of colors of the screen; it must also be good for OpenGL, with a depth */
    struct { void *visual; unsigned long id; int screen, depth, class_; unsigned long red, green, blue; int size, bits; } wish = {0}, *found;
    int count = 0, can = 0, two = 0, deep = 0;
    wish.id = XVisualIDFromVisual(XDefaultVisual(gpu_display, XDefaultScreen(gpu_display)));
    found = XGetVisualInfo(gpu_display, 1, &wish, &count);
    if (!found) return false;
    config(gpu_display, found, 1, &can);
    config(gpu_display, found, 5, &two);
    config(gpu_display, found, 12, &deep);
    gpu_context = can && two && deep >= 16 ? create(gpu_display, found, NULL, 1) : NULL;
    XFree(found);
    if (!gpu_context || !make(gpu_display, (unsigned long)(uintptr_t)gpu.window, gpu_context)) return false;
#define F(result, name, inputs) *(void **)&gl##name = find("gl" #name);
    GL_FUNCTIONS
    F(void, GenerateMipmap, (unsigned))
#undef F
    int (*swap_each)(int) = (int (*)(int))find("glXSwapIntervalMESA");
    if (swap_each) swap_each(0);
    return true;
}
static void show_buffer(void) { glx_swap(gpu_display, (unsigned long)(uintptr_t)gpu.window); }

/* The window closes its display. A context that is still in use would use it again when the next one starts. */
static void close_context(void) {
    void *library = dlopen("libGL.so.1", RTLD_NOW | RTLD_GLOBAL);
    int (*make)(void *, unsigned long, void *) = (int (*)(void *, unsigned long, void *))dlsym(library, "glXMakeCurrent");
    void (*drop)(void *, void *) = (void (*)(void *, void *))dlsym(library, "glXDestroyContext");
    make(gpu_display, 0, NULL);
    if (drop) drop(gpu_display, gpu_context);
    gpu_context = NULL;
}
#endif

/* Windows has one name for a window, and Linux two: the display and the window */
static void *gpu_window(void) { return kurz_window_system(1) ? kurz_window_system(1) : kurz_window_system(0); }

static unsigned program_of(const char *corner, const char *dot, const char *const *names) {
    unsigned program = glCreateProgram(), parts[2] = {glCreateShader(GL_VERTEX_SHADER), glCreateShader(GL_FRAGMENT_SHADER)};
    const char *code[2] = {corner, dot};
    for (int i = 0; i < 2; i++) {
        glShaderSource(parts[i], 1, &code[i], NULL);
        glCompileShader(parts[i]);
        glAttachShader(program, parts[i]);
    }
    for (unsigned i = 0; names[i]; i++) glBindAttribLocation(program, i, names[i]);
    glLinkProgram(program);
    int is_fine = 0;
    glGetProgramiv(program, GL_LINK_STATUS, &is_fine);
    return is_fine ? program : 0;
}

static bool make_programs(void) {
    static const char *const names[] = {"place", "way", "on", "color", NULL}, *const corners[] = {"place", NULL};
    gpu.shapes = program_of(
        "#version 110\n"
        "attribute vec3 place, way, color; attribute vec2 on; uniform mat3 both, turn; uniform vec3 middle, sun, size; uniform float shade, is_flat;\n"
        "varying vec3 paint; varying vec2 at; varying float away;\n"
        "void main() {\n"
        "    vec3 seen = both * place + middle;\n"
        "    float light = is_flat > 0.5 ? 1.0 : shade + (1.0 - shade) * max(0.0, dot(turn * way, sun));\n"
        "    paint = color * light / 255.0; at = on; away = seen.z;\n"
        "    gl_Position = vec4(seen.x * size.x, seen.y * size.y, seen.z * 1.00002 - 0.100001, seen.z);\n"
        "}\n",
        "#version 110\n"
        "uniform sampler2D picture; uniform vec3 sky; uniform float mist, has_picture;\n"
        "varying vec3 paint; varying vec2 at; varying float away;\n"
        "void main() {\n"
        "    vec3 result = clamp(paint, 0.0, 1.0);\n"
        "    if (has_picture > 0.5) { vec4 dots = texture2D(picture, at); if (dots.a < 0.5) discard; result *= dots.rgb; }\n"
        "    if (mist > 0.0) result = mix(result, sky, clamp((away / mist - 0.5) * 2.0, 0.0, 1.0));\n"
        "    gl_FragColor = vec4(result, 1.0);\n"
        "}\n", names);
    gpu.flat = program_of(
        "#version 110\n"
        "attribute vec2 place; varying vec2 at;\n"
        "void main() { at = vec2(place.x, 1.0 - place.y); gl_Position = vec4(place * 2.0 - 1.0, 0.0, 1.0); }\n",
        "#version 110\n"
        "uniform sampler2D picture; varying vec2 at;\n"
        "void main() { vec4 dots = texture2D(picture, at); if (dots.a > 0.5) discard; gl_FragColor = vec4(dots.rgb, 1.0); }\n", corners);
    if (!gpu.shapes || !gpu.flat) return false;
#define FIND(name) gpu.name = glGetUniformLocation(gpu.shapes, #name)
    FIND(both), FIND(middle), FIND(turn), FIND(sun), FIND(shade), FIND(is_flat), FIND(size), FIND(sky), FIND(mist), FIND(has_picture);
#undef FIND
    static const float square[] = {0, 0, 1, 0, 1, 1, 0, 0, 1, 1, 0, 1};
    glGenBuffers(1, &gpu.corners);
    glBindBuffer(GL_ARRAY_BUFFER, gpu.corners);
    glBufferData(GL_ARRAY_BUFFER, sizeof square, square, GL_STATIC_DRAW);
    glGenTextures(1, &gpu.screen);
    glBindTexture(GL_TEXTURE_2D, gpu.screen);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_WRAP_T, GL_CLAMP_TO_EDGE);
    return true;
}

/* What was drawn with the window goes on top of the shapes */
static bool draw_flat(void) {
    int width, height, scale;
    bool is_test;
    uint32_t *pixels = kurz_window_picture(&width, &height, &scale, &is_test);
    if (!pixels || !gpu.is_open || kurz_window_count() != gpu.number) return false;
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glUseProgram(gpu.flat);
    glBindTexture(GL_TEXTURE_2D, gpu.screen);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_BGRA, GL_UNSIGNED_BYTE, pixels);
    glBindBuffer(GL_ARRAY_BUFFER, gpu.corners);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, 0, 0, NULL);
    glDrawArrays(GL_TRIANGLES, 0, 6);
    return true;
}

static bool gpu_show(void) {
    int width, height, scale;
    bool is_test;
    if (gpu.is_open && !kurz_window_picture(&width, &height, &scale, &is_test)) {
        close_context();                                    /* the window is about to close */
        gpu.is_open = false;
        return false;
    }
    if (!draw_flat()) return false;
    show_buffer();
    return true;
}

/* For tests: takes the picture of the graphics card back into the window */
bool kurz_space_read(void) {
    int width, height, scale;
    bool is_test;
    uint32_t *pixels = kurz_window_picture(&width, &height, &scale, &is_test);
    if (!pixels || !uses_gpu || scale != 1 || !draw_flat()) return false;
    uint32_t *line = malloc((size_t)width * 4);
    if (!line) return false;
    glReadPixels(0, 0, width, height, GL_BGRA, GL_UNSIGNED_BYTE, pixels);
    for (int y = 0; y < height / 2; y++) {
        uint32_t *a = pixels + (size_t)y * (size_t)width, *b = pixels + (size_t)(height - 1 - y) * (size_t)width;
        memcpy(line, a, (size_t)width * 4);
        memcpy(a, b, (size_t)width * 4);
        memcpy(b, line, (size_t)width * 4);
    }
    free(line);
    for (int i = 0; i < width * height; i++) pixels[i] &= 0xffffff;
    return true;
}

static bool gpu_start(int width, int height, int scale) {
    void *window = gpu_window();
    if (gpu.is_impossible || !window) return false;
    if (!gpu.is_open || kurz_window_count() != gpu.number) {
        gpu.window = window;
        gpu.number = kurz_window_count();
        gpu.is_open = false;
        for (int i = 0; i < shape_count; i++) shapes[i].buffer = 0;
        for (int i = 0; i < picture_count; i++) pictures[i].name = 0;
        bool is_fine = open_context();
#define F(result, name, inputs) is_fine = is_fine && gl##name;
        GL_FUNCTIONS
#undef F
        if (!is_fine || !make_programs()) {
            gpu.is_impossible = true;
            return false;
        }
        gpu.is_open = true;
    }
    kurz_window_show_with(gpu_show);
    glViewport(0, 0, width * scale, height * scale);
    float red = (float)(view.sky >> 16 & 255) / 255, green = (float)(view.sky >> 8 & 255) / 255, blue = (float)(view.sky & 255) / 255;
    glClearColor(red, green, blue, 1);
    glClear(GL_COLOR_DEPTH);
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);
    glUseProgram(gpu.shapes);
    glUniform3f(gpu.sun, view.sun[0], view.sun[1], view.sun[2]);
    glUniform3f(gpu.size, 2 * view.sharp / (float)width, 2 * view.sharp / (float)height, 0);
    glUniform3f(gpu.sky, red, green, blue);
    glUniform1f(gpu.shade, view.shade);
    glUniform1f(gpu.mist, view.mist);
    return true;
}

static void gpu_forget(Shape *shape) {
    if (shape->buffer && gpu.is_open && kurz_window_count() == gpu.number) glDeleteBuffers(1, &shape->buffer);
}

static void gpu_draw(Shape *shape, Picture *picture, float middle[3], float both[3][3], float m[3][3], bool is_flat) {
    glUseProgram(gpu.shapes);
    if (shape->buffer) glBindBuffer(GL_ARRAY_BUFFER, shape->buffer);
    else {
        glGenBuffers(1, &shape->buffer);
        glBindBuffer(GL_ARRAY_BUFFER, shape->buffer);
        glBufferData(GL_ARRAY_BUFFER, (ptrdiff_t)shape->count * PARTS * (ptrdiff_t)sizeof(float), shape->corners, GL_STATIC_DRAW);
    }
    static const int sizes[4] = {3, 3, 2, 3};
    uintptr_t start = 0;
    for (unsigned i = 0; i < 4; i++) {
        glEnableVertexAttribArray(i);
        glVertexAttribPointer(i, sizes[i], GL_FLOAT, 0, PARTS * sizeof(float), (const void *)start);
        start += (uintptr_t)sizes[i] * sizeof(float);
    }
    if (picture && picture->name) glBindTexture(GL_TEXTURE_2D, picture->name);
    else if (picture) {
        glGenTextures(1, &picture->name);
        glBindTexture(GL_TEXTURE_2D, picture->name);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, picture->width, picture->height, 0, GL_BGRA, GL_UNSIGNED_BYTE, picture->pixels);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN, glGenerateMipmap ? GL_NEAREST_MIPMAP_LINEAR : GL_NEAREST);
        if (glGenerateMipmap) glGenerateMipmap(GL_TEXTURE_2D);
    }
    if (shape->is_closed) glEnable(GL_CULL_FACE);
    else glDisable(GL_CULL_FACE);
    float a[9], b[9];                                       /* OpenGL wants column after column */
    for (int i = 0; i < 9; i++) a[i] = both[i % 3][i / 3], b[i] = m[i % 3][i / 3];
    glUniformMatrix3fv(gpu.both, 1, 0, a);
    glUniformMatrix3fv(gpu.turn, 1, 0, b);
    glUniform3f(gpu.middle, middle[0], middle[1], middle[2]);
    glUniform1f(gpu.is_flat, is_flat);
    glUniform1f(gpu.has_picture, picture != NULL);
    glDrawArrays(GL_TRIANGLES, 0, shape->count);
}
#endif
