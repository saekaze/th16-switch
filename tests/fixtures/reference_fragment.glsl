#version 330 core
in vec4 v_diffuse;
in vec4 v_specular;
in vec2 v_tex;
in float v_fog;

uniform sampler2D u_texture;
uniform ivec4 u_ops;        // color op, alpha op, fog on, -
uniform ivec4 u_color_args; // arg1, arg2, arg0
uniform ivec4 u_alpha_args;
uniform ivec4 u_alpha_test; // enabled, function, reference
uniform vec4 u_tfactor;
uniform vec4 u_fog_color;

out vec4 o_color;

vec4 g_tex;

vec4 arg(int a, vec4 current)
{
    int sel = a & 15;
    vec4 r;
    if (sel == 0) r = v_diffuse;
    else if (sel == 1) r = current;
    else if (sel == 2) r = g_tex;
    else if (sel == 3) r = u_tfactor;
    else if (sel == 4) r = v_specular;
    else r = vec4(0.0);
    if ((a & 16) != 0) r = vec4(1.0) - r;
    if ((a & 32) != 0) r = vec4(r.a);
    return r;
}

vec4 op(int o, vec4 a1, vec4 a2, vec4 a0, vec4 current)
{
    if (o == 2) return a1;
    if (o == 3) return a2;
    if (o == 4) return a1 * a2;
    if (o == 5) return a1 * a2 * 2.0;
    if (o == 6) return a1 * a2 * 4.0;
    if (o == 7) return a1 + a2;
    if (o == 8) return a1 + a2 - 0.5;
    if (o == 9) return (a1 + a2 - 0.5) * 2.0;
    if (o == 10) return a1 - a2;
    if (o == 11) return a1 + a2 - a1 * a2;
    if (o == 12) return mix(a2, a1, v_diffuse.a);
    if (o == 13) return mix(a2, a1, g_tex.a);
    if (o == 14) return mix(a2, a1, u_tfactor.a);
    if (o == 15) return a1 + a2 * (1.0 - g_tex.a);
    if (o == 16) return mix(a2, a1, current.a);
    if (o == 25) return a0 + a1 * a2;
    if (o == 26) return mix(a2, a1, a0);
    return current;
}

void main()
{
    g_tex = texture(u_texture, v_tex);
    vec4 current = v_diffuse;
    vec4 result = current;
    if (u_ops.x != 1)
    {
        vec4 c = op(u_ops.x, arg(u_color_args.x, current), arg(u_color_args.y, current),
                    arg(u_color_args.z, current), current);
        result.rgb = clamp(c.rgb, 0.0, 1.0);
        if (u_ops.y != 1)
        {
            vec4 a = op(u_ops.y, arg(u_alpha_args.x, current), arg(u_alpha_args.y, current),
                        arg(u_alpha_args.z, current), current);
            result.a = clamp(a.a, 0.0, 1.0);
        }
    }
    if (u_alpha_test.x != 0)
    {
        int a = int(floor(result.a * 255.0 + 0.5));
        int ref = u_alpha_test.z;
        int f = u_alpha_test.y;
        bool pass = f == 8 || (f == 2 && a < ref) || (f == 3 && a == ref) || (f == 4 && a <= ref) ||
                    (f == 5 && a > ref) || (f == 6 && a != ref) || (f == 7 && a >= ref);
        if (!pass) discard;
    }
    if (u_ops.z != 0)
    {
        result.rgb = mix(u_fog_color.rgb, result.rgb, v_fog);
    }
    o_color = result;
}
