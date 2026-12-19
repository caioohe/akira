#!/usr/bin/env python3
"""Exercise the actual HUD fragment shader using Mesa's headless software GL.

Run: python3 tests/lsfg/test_hud_protection.py
Requires Linux libEGL, libGL and Mesa llvmpipe, not a Switch, DLL or real game.
The interpolated frames are deliberately synthetic; this is a shader behavior
test, not an LSFG quality or Tegra performance benchmark.
"""
import ctypes as C
import os
from pathlib import Path

os.environ.setdefault("EGL_PLATFORM", "surfaceless")
os.environ.setdefault("LIBGL_ALWAYS_SOFTWARE", "1")
# llvmpipe may advertise 4.5; this shader uses only features available there.
os.environ.setdefault("MESA_GL_VERSION_OVERRIDE", "4.6")
os.environ.setdefault("MESA_GLSL_VERSION_OVERRIDE", "460")

P, I, U, F, S = C.c_void_p, C.c_int, C.c_uint, C.c_float, C.c_char_p
egl, gl = C.CDLL("libEGL.so.1"), C.CDLL("libGL.so.1")


def bind(lib, name, ret, *args):
    fn = getattr(lib, name)
    fn.restype, fn.argtypes = ret, list(args)
    return fn


def values(*v):
    return (I * len(v))(*v)


W = H = 16
get_display = bind(egl, "eglGetDisplay", P, P)
display = get_display(None)
assert display and bind(egl, "eglInitialize", U, P, P, P)(display, None, None)
assert bind(egl, "eglBindAPI", U, U)(0x30A2)  # EGL_OPENGL_API
config, n = P(), I()
attrs = values(0x3033, 1, 0x3040, 8, 0x3024, 8, 0x3023, 8, 0x3022, 8, 0x3021, 8, 0x3038)
assert bind(egl, "eglChooseConfig", U, P, P, P, I, P)(display, attrs, C.byref(config), 1, C.byref(n)) and n.value
surface = bind(egl, "eglCreatePbufferSurface", P, P, P, P)(display, config, values(0x3057, W, 0x3056, H, 0x3038))
context = bind(egl, "eglCreateContext", P, P, P, P, P)(display, config, None, values(0x3098, 4, 0x30FB, 6, 0x30FD, 1, 0x3038))
make_current = bind(egl, "eglMakeCurrent", U, P, P, P, P)
assert surface and context and make_current(display, surface, surface, context)
get_string = bind(gl, "glGetString", S, U)
print("GL renderer:", get_string(0x1F01).decode())


def shader(kind, source):
    obj = bind(gl, "glCreateShader", U, U)(kind)
    src = S(source.encode())
    bind(gl, "glShaderSource", None, U, I, P, P)(obj, 1, C.byref(src), None)
    bind(gl, "glCompileShader", None, U)(obj)
    ok = I()
    bind(gl, "glGetShaderiv", None, U, U, P)(obj, 0x8B81, C.byref(ok))
    log = C.create_string_buffer(16384)
    bind(gl, "glGetShaderInfoLog", None, U, I, P, P)(obj, len(log), None, log)
    assert ok.value, log.value.decode()
    return obj


vert = shader(0x8B31, """#version 460
layout(location=0) out vec2 vTexCoord;
void main() {
    vec2 pos = vec2((gl_VertexID << 1) & 2, gl_VertexID & 2);
    vTexCoord = pos;
    gl_Position = vec4(pos * 2.0 - 1.0, 0.0, 1.0);
}
""")
source = Path(__file__).resolve().parents[2] / "resources/video/deko3d/shaders/lsfg_hud_fsh.glsl"
frag = shader(0x8B30, source.read_text())
program = bind(gl, "glCreateProgram", U)()
for s in (vert, frag):
    bind(gl, "glAttachShader", None, U, U)(program, s)
bind(gl, "glLinkProgram", None, U)(program)
ok = I()
bind(gl, "glGetProgramiv", None, U, U, P)(program, 0x8B82, C.byref(ok))
log = C.create_string_buffer(16384)
bind(gl, "glGetProgramInfoLog", None, U, I, P, P)(program, len(log), None, log)
assert ok.value, log.value.decode()
bind(gl, "glUseProgram", None, U)(program)
vao, tex = U(), (U * 3)()
bind(gl, "glGenVertexArrays", None, I, P)(1, C.byref(vao))
bind(gl, "glBindVertexArray", None, U)(vao)
bind(gl, "glGenTextures", None, I, P)(3, tex)
bind(gl, "glViewport", None, I, I, I, I)(0, 0, W, H)
bind(gl, "glDisable", None, U)(0x0BD0)  # GL_DITHER
active = bind(gl, "glActiveTexture", None, U)
bind_texture = bind(gl, "glBindTexture", None, U, U)
param = bind(gl, "glTexParameteri", None, U, U, I)
upload = bind(gl, "glTexImage2D", None, U, I, I, I, I, I, U, U, P)
draw = bind(gl, "glDrawArrays", None, U, I, I)
read = bind(gl, "glReadPixels", None, I, I, I, I, U, U, P)
error = bind(gl, "glGetError", U)


def pixel(value):
    return (value, value, value, 255) if isinstance(value, int) else (*value, 255)


def image(value):
    return bytearray(pixel(value) * (W * H))


def put(img, x, y, value):
    pos = 4 * (y * W + x)
    img[pos:pos + 4] = bytes(pixel(value))


def get(img, x, y):
    pos = 4 * (y * W + x)
    return tuple(img[pos:pos + 4])


ubo = U()
bind(gl, "glGenBuffers", None, I, P)(1, C.byref(ubo))
bind(gl, "glBindBuffer", None, U, U)(0x8A11, ubo)
bind(gl, "glBindBufferBase", None, U, U, U)(0x8A11, 0, ubo)
set_mode = bind(gl, "glBufferData", None, U, C.c_ssize_t, P, U)


def render(current, previous, generated, center=-1, hud=True, auto=False):
    set_mode(0x8A11, 16, (F * 4)(center, float(hud), float(auto), 0), 0x88E4)
    for i, img in enumerate((current, previous, generated)):
        active(0x84C0 + i)
        bind_texture(0x0DE1, tex[i])
        for key, value in ((0x2801, 0x2601), (0x2800, 0x2601), (0x2802, 0x812F), (0x2803, 0x812F)):
            param(0x0DE1, key, value)
        upload(0x0DE1, 0, 0x8058, W, H, 0, 0x1908, 0x1401, (C.c_ubyte * len(img)).from_buffer_copy(img))
    draw(4, 0, 3)
    out = (C.c_ubyte * (W * H * 4))()
    read(0, 0, W, H, 0x1908, 0x1401, out)
    assert error() == 0
    return bytes(out)


# A moving dot crosses beside a stationary line. The correct intermediate
# position differs from both endpoints; an edge alone cannot identify a HUD.
cur, prev, gen = image(20), image(20), image(20)
for img in (cur, prev, gen):
    for y in range(H):
        put(img, 7, y, 240)
put(prev, 8, 3, 240)
put(cur, 8, 13, 240)
put(gen, 8, 8, 240)
crossing = render(cur, prev, gen)
print("Moving dot at midpoint, expected 240, got", get(crossing, 8, 8)[0])
assert crossing == bytes(gen)
print("PASS: foreground crossing a stable contour")

# Periodic scrolling stripes can coincide at the endpoints but invert at
# the midpoint. A replacement would put the old phase back on screen.
cur, prev, gen = image(20), image(20), image(20)
for y in range(H):
    for x in range(W):
        put(cur if x % 2 else gen, x, y, 240)
prev = cur[:]
assert render(cur, prev, gen) == bytes(gen)
print("PASS: scrolling stripe phase preserved")

# A stable single-pixel glyph edge and a ghost on the adjacent dark pixel.
cur = image(20)
for y in range(3, 13):
    put(cur, 8, y, 240)
prev, gen = cur[:], cur[:]
for y in range(3, 13):
    put(gen, 8, y, 130)
    put(gen, 9, y, 130)
out = render(cur, prev, gen)
assert get(out, 8, 8) == pixel(162), get(out, 8, 8)
assert get(out, 9, 8) == pixel(98), get(out, 9, 8)
assert all(abs(a-b) <= 32 for a,b in zip(out, gen))
print("PASS: stable glyph blur and adjacent halo reduced with bounded correction")

# Stable but uniform background must not erase a real moving object midpoint.
cur, prev, gen = image(20), image(20), image(20)
put(prev, 2, 8, 240)
put(cur, 13, 8, 240)
put(gen, 8, 8, 240)
assert render(cur, prev, gen) == bytes(gen)
print("PASS: moving object preserved over flat background")

# Large changes at the source pixel are not stable, even next to a fixed edge.
cur, prev, gen = image(20), image(20), image(20)
for img in (cur, prev, gen):
    put(img, 7, 8, 240)
put(cur, 8, 8, 200)
put(prev, 8, 8, 40)
put(gen, 8, 8, 100)
assert render(cur, prev, gen) == bytes(gen)
print("PASS: moving UI/scene content not replaced")

# Small video-encoding noise on both sides of a fixed colored glyph.
cur, prev, gen = image(20), image(22), image(21)
put(cur, 8, 8, (20, 220, 30))
put(prev, 8, 8, (22, 218, 31))
put(gen, 8, 8, (20, 140, 30))
assert render(cur, prev, gen) == bytes(gen)  # one-sided change
put(gen, 9, 8, (21, 100, 25))
color = render(cur, prev, gen)
assert 140 < get(color, 8, 8)[1] <= 172 and 68 <= get(color, 9, 8)[1] < 100
print("PASS: colored glyph protected despite compression-size noise")

# Interpolation already agrees closely; preserve its exact values.
cur, prev, gen = image(20), image(20), image(20)
put(cur, 8, 8, 240)
put(prev, 8, 8, 240)
put(gen, 8, 8, 237)
assert render(cur, prev, gen) == bytes(gen)
print("PASS: negligible differences left untouched")

# A full-screen scene cut does not satisfy the temporal agreement condition.
assert render(image(220), image(15), image(120)) == bytes(image(120))
print("PASS: scene cut unchanged by HUD repair")

# Clamp-to-edge at the image border; no wrap-around or invalid samples.
cur, prev, gen = image(20), image(20), image(20)
for img in (cur, prev):
    put(img, 0, 0, 240)
put(gen, 0, 0, 100)
assert render(cur, prev, gen) == bytes(gen)
put(gen, 0, 0, 130)
put(gen, 1, 0, 130)
border = render(cur, prev, gen)
assert get(border, 0, 0) == pixel(162) and get(border, 1, 0) == pixel(98)
assert get(border, W-1, 0) == pixel(20)
print("PASS: border glyph repair without wrap-around")

# Translucent/animated UI can change with the background and is intentionally
# not force-restored; prevents stale text and obvious freezing.
cur, prev, gen = image(40), image(160), image(100)
for img, value in ((cur, 180), (prev, 230), (gen, 205)):
    put(img, 8, 8, value)
assert render(cur, prev, gen) == bytes(gen)
print("PASS: unstable translucent UI left to LSFG")

# Simulate a head erased by interpolation while the background pans.
for hud in (False, True):
    for center in (0.36, 0.50, 0.64):
        cur, prev, gen = image(175), image(90), image(140)
        x = int(center * W)
        for y in range(6, 10):
            put(cur, x, y, (35, 26, 15))
            put(prev, x - 1, y, (36, 24, 13))
        unprotected = render(cur, prev, gen, -1, hud)
        assert get(unprotected, x, 8) == pixel(140)
        protected = render(cur, prev, gen, center, hud)
        for y in range(6, 10):
            assert get(protected, x, y) == get(cur, x, y)
        assert get(protected, 0, 8) == get(gen, 0, 8)
        assert get(protected, W-1, 8) == get(gen, W-1, 8)
        print("PASS: synthetic silhouette restored, HUD", hud, "anchor", center)

# A fast object crosses a flat background between the two real frames.
cur, prev, gen = image(25), image(25), image(25)
for img, start in ((prev, 1), (gen, 6), (cur, 11)):
    for y in range(5, 11):
        for x in range(start, start + 4):
            put(img, x, y, 200)
assert render(cur, prev, gen, hud=False, auto=True) == bytes(gen)
print("PASS: adaptive mode preserves a moving block on a flat background")

# Cover all positions in the original dropout reproduction, including
# off-centre ones. A correct shifted feature must not be duplicated.
for hud in (False, True):
    for x in range(3, 14):
        cur, prev, gen = image(175), image(90), image(140)
        for y in range(6, 10):
            put(cur, x, y, 35)
            put(prev, x-1, y, 35)
        out = render(cur, prev, gen, hud=hud, auto=True)
        assert all(get(out, x, y) == pixel(35) for y in range(6, 10))
        assert get(out, x-1, 8) == pixel(140)
        assert render(cur, image(90), gen, hud=hud, auto=True) == bytes(gen)
        for y in range(6, 10):
            put(gen, x-1, y, 35)
        assert render(cur, prev, gen, hud=hud, auto=True) == bytes(gen)
    print("PASS: adaptive dropout, disocclusion and correct shift at 11 positions, HUD", hud)

make_current(display, None, None, None)
bind(egl, "eglDestroyContext", U, P, P)(display, context)
bind(egl, "eglDestroySurface", U, P, P)(display, surface)
bind(egl, "eglTerminate", U, P)(display)
