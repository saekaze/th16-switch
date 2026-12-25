#!/usr/bin/env python3
"""Compare upstream and optimized GL fragment shaders with random states.

Requires an OpenGL 3.3-capable SDL2 and a display (e.g. xvfb-run -a python3
shader_compare.py). This checks host driver output, not the Switch GPU.
"""
import ctypes as C
import pathlib
import random

HERE = pathlib.Path(__file__).resolve().parent
source = (HERE.parent / 'upstream/port/src/d3d9_gl.cpp').read_text()
new = source.split('const char kShaderFs[] = R"(', 1)[1].split(')";', 1)[0]
old = (HERE / 'fixtures/reference_fragment.glsl').read_text()
sdl = C.CDLL('libSDL2-2.0.so.0')
def sdl_fn(name, result, *args):
    f = getattr(sdl, name); f.restype = result; f.argtypes = args; return f
I, U, F, P, S = C.c_int, C.c_uint, C.c_float, C.c_void_p, C.c_char_p
init = sdl_fn('SDL_Init', I, U)
attr = sdl_fn('SDL_GL_SetAttribute', I, I, I)
window = sdl_fn('SDL_CreateWindow', P, S, I, I, I, I, U)
context = sdl_fn('SDL_GL_CreateContext', P, P)
get = sdl_fn('SDL_GL_GetProcAddress', P, S)
err = sdl_fn('SDL_GetError', S)
if init(0x20): raise RuntimeError(err())
for k,v in [(17,3),(18,3),(21,1),(0,8),(1,8),(2,8),(3,8),(5,1)]:
    if attr(k,v): raise RuntimeError(err())
w=window(b'GL shader check',0,0,4,4,0x2|0x8)
if not w or not context(w): raise RuntimeError(err())
def gl(name, result, *args):
    p=get(name.encode());
    if not p: raise RuntimeError('missing '+name)
    return C.CFUNCTYPE(result,*args)(p)
create_shader=gl('glCreateShader',U,U)
shader_source=gl('glShaderSource',None,U,I,C.POINTER(S),C.POINTER(I))
compile_shader=gl('glCompileShader',None,U)
get_shader=gl('glGetShaderiv',None,U,U,C.POINTER(I))
shader_log=gl('glGetShaderInfoLog',None,U,I,C.POINTER(I),P)
create_program=gl('glCreateProgram',U)
attach=gl('glAttachShader',None,U,U)
link=gl('glLinkProgram',None,U)
get_program=gl('glGetProgramiv',None,U,U,C.POINTER(I))
program_log=gl('glGetProgramInfoLog',None,U,I,C.POINTER(I),P)
use=gl('glUseProgram',None,U)
location=gl('glGetUniformLocation',I,U,S)
u4f=gl('glUniform4f',None,I,F,F,F,F)
u4i=gl('glUniform4i',None,I,I,I,I,I)
u1i=gl('glUniform1i',None,I,I)
gen_va=gl('glGenVertexArrays',None,I,C.POINTER(U)); bind_va=gl('glBindVertexArray',None,U)
gen_tex=gl('glGenTextures',None,I,C.POINTER(U)); bind_tex=gl('glBindTexture',None,U,U)
tex_param=gl('glTexParameteri',None,U,U,I)
tex_image=gl('glTexImage2D',None,U,I,I,I,I,I,U,U,P)
clear_color=gl('glClearColor',None,F,F,F,F); clear=gl('glClear',None,U)
viewport=gl('glViewport',None,I,I,I,I); draw=gl('glDrawArrays',None,U,I,I)
read=gl('glReadPixels',None,I,I,I,I,U,U,P)
vertex='''#version 330 core
uniform vec4 k_diffuse; uniform vec4 k_specular; uniform vec4 k_fog;
out vec4 v_diffuse; out vec4 v_specular; out vec2 v_tex; out float v_fog;
void main() { vec2 p[3]=vec2[3](vec2(-1,-1),vec2(3,-1),vec2(-1,3));
 gl_Position=vec4(p[gl_VertexID],0,1); v_diffuse=k_diffuse;
 v_specular=k_specular; v_tex=vec2(0.5); v_fog=k_fog.x; }
'''
def compile_one(kind, code):
    shader=create_shader(kind); raw=code.encode(); p=S(raw)
    shader_source(shader,1,C.byref(p),None); compile_shader(shader)
    status=I(); get_shader(shader,0x8b81,C.byref(status))
    if not status.value:
        buf=C.create_string_buffer(8192); shader_log(shader,len(buf),None,buf)
        raise RuntimeError(buf.value.decode(errors='replace'))
    return shader
def program(fragment):
    p=create_program(); attach(p,compile_one(0x8b31,vertex)); attach(p,compile_one(0x8b30,fragment)); link(p)
    status=I(); get_program(p,0x8b82,C.byref(status))
    if not status.value:
        buf=C.create_string_buffer(8192); program_log(p,len(buf),None,buf)
        raise RuntimeError(buf.value.decode(errors='replace'))
    return p
programs=[program(old),program(new)]
vao=U(); gen_va(1,C.byref(vao)); bind_va(vao.value)
tex=U(); gen_tex(1,C.byref(tex)); bind_tex(0x0de1,tex.value)
tex_param(0x0de1,0x2801,0x2600); tex_param(0x0de1,0x2800,0x2600)
viewport(0,0,4,4)
rng=random.Random(1608)
def run(p, vals):
    use(p)
    def put4(name, values, floating=False):
        loc=location(p,name.encode())
        if loc!=-1: (u4f if floating else u4i)(loc,*values)
    for name in ('k_diffuse','k_specular','k_fog','u_tfactor','u_fog_color'):
        put4(name,vals[name],True)
    for name in ('u_ops','u_color_args','u_alpha_args','u_alpha_test'):
        put4(name,vals[name])
    u1i(location(p,b'u_texture'),0)
    clear_color(.17,.29,.41,.61); clear(0x4000); draw(0x0004,0,3)
    pixel=(C.c_ubyte*4)(); read(1,1,1,1,0x1908,0x1401,pixel)
    return bytes(pixel)
for i in range(2000):
    def vf(): return [rng.random() for _ in range(4)]
    def arg(): return rng.randrange(5) | rng.choice([0,0,0,16,32])
    vals={k:vf() for k in ('k_diffuse','k_specular','k_fog','u_tfactor','u_fog_color')}
    vals.update(u_ops=[rng.choice([1,2,3,4,5,7,10,13,25,26]),rng.choice([1,2,3,4,5,7,10,13,25,26]),rng.randrange(2),0],
                u_color_args=[arg(),arg(),arg(),0], u_alpha_args=[arg(),arg(),arg(),0],
                u_alpha_test=[rng.randrange(2),rng.randrange(1,9),rng.randrange(256),0])
    # Force many cases through the new fast path, in all argument orders.
    if i % 2 == 0:
        vals['u_ops'][:2]=[4,4]
        vals['u_color_args'][:2]=rng.choice([[0,2],[2,0]])
        vals['u_alpha_args'][:2]=rng.choice([[0,2],[2,0]])
    rgba=(C.c_ubyte*4)(*[rng.randrange(256) for _ in range(4)])
    tex_image(0x0de1,0,0x8058,1,1,0,0x1908,0x1401,rgba)
    a,b=[run(p,vals) for p in programs]
    if a!=b: raise AssertionError('pixel mismatch case %s: %s vs %s, state %r' % (i,a.hex(),b.hex(),vals))
print('2000 original/optimized shader pixel comparisons passed')
