#pragma once
#include "heal_common.h"
#include "heal_light.h"
#include "heal_memory.h"
#include "MinHook.h"
#include <unordered_map>

namespace heal::overlay {

struct Shared {
    std::atomic<bool> player_ok{false};
    std::atomic<bool> pending_click{false};
    std::atomic<ULONGLONG> last_cast{0};
    std::atomic<bool> light_pending{false};
    std::atomic<bool> light_active{false};
    std::atomic<ULONGLONG> last_light_cast{0};
    std::atomic<int> light_mode{0};
    std::mutex mu;
    uintptr_t slot = 0;
    Layout layout{};

    void locate(uintptr_t s, const Layout& l) {
        std::lock_guard<std::mutex> lock(mu);
        slot = s;
        layout = l;
        player_ok.store(true, std::memory_order_release);
    }

    void lost() { player_ok.store(false, std::memory_order_release); }
};

inline const Config* g_cfg = nullptr;
inline Shared* g_shared = nullptr;
inline Log* g_log = nullptr;

inline std::atomic<uint64_t> g_rect_xy{0};
inline std::atomic<uint64_t> g_rect_wh{0};
inline std::atomic<uint64_t> g_rect2_xy{0};
inline std::atomic<uint64_t> g_rect2_wh{0};

inline BOOL (WINAPI* g_real_swap)(HDC) = nullptr;
inline std::atomic<bool> g_hook_installed{false};
inline bool g_hook_failed = false;
inline ULONGLONG g_last_install_poll = 0;
inline DWORD g_mouse_tid = 0;
inline std::atomic<bool> g_swallowed_down{false};
inline std::atomic<bool> g_swallowed_down2{false};

namespace gl {

constexpr unsigned blend = 0x0BE2;
constexpr unsigned depth_test = 0x0B71;
constexpr unsigned scissor_test = 0x0C11;
constexpr unsigned cull_face = 0x0B44;
constexpr unsigned src_alpha = 0x0302;
constexpr unsigned one_minus_src_alpha = 0x0303;
constexpr unsigned one = 0x0001;
constexpr unsigned texture_2d = 0x0DE1;
constexpr unsigned rgba = 0x1908;
constexpr unsigned texture0 = 0x84C0;
constexpr unsigned texture_binding_2d = 0x8069;
constexpr unsigned nearest = 0x2600;
constexpr unsigned clamp_to_edge = 0x812F;
constexpr unsigned min_filter = 0x2801;
constexpr unsigned mag_filter = 0x2800;
constexpr unsigned wrap_s = 0x2802;
constexpr unsigned wrap_t = 0x2803;
constexpr unsigned framebuffer = 0x8D40;
constexpr unsigned read_framebuffer = 0x8CA8;
constexpr unsigned draw_framebuffer = 0x8CA9;
constexpr unsigned read_framebuffer_binding = 0x8CAA;
constexpr unsigned draw_framebuffer_binding = 0x8CA6;
constexpr unsigned back = 0x0405;
constexpr unsigned read_buffer_enum = 0x0C02;
constexpr unsigned active_texture_enum = 0x84E0;
constexpr unsigned blend_src_rgb = 0x80C8;
constexpr unsigned blend_dst_rgb = 0x80C9;
constexpr unsigned blend_src_alpha = 0x80CB;
constexpr unsigned blend_dst_alpha = 0x80CA;
constexpr unsigned viewport_enum = 0x0BA2;
constexpr unsigned array_buffer = 0x8892;
constexpr unsigned array_buffer_binding = 0x8B8C;
constexpr unsigned vertex_array_binding = 0x85B5;
constexpr unsigned current_program = 0x8B8D;
constexpr unsigned stream_draw = 0x88E0;
constexpr unsigned triangle_strip = 0x0005;
constexpr unsigned float_type = 0x1406;
constexpr unsigned vertex_shader = 0x8B31;
constexpr unsigned fragment_shader = 0x8B30;
constexpr unsigned compile_status = 0x8B81;
constexpr unsigned link_status = 0x8B82;

struct Api {
    HGLRC (WINAPI* current_context)() = nullptr;
    unsigned (WINAPI* create_shader)(unsigned) = nullptr;
    void (WINAPI* shader_source)(unsigned, int, const char* const*, const int*) = nullptr;
    void (WINAPI* compile_shader)(unsigned) = nullptr;
    void (WINAPI* get_shader_iv)(unsigned, unsigned, int*) = nullptr;
    unsigned (WINAPI* create_program)() = nullptr;
    void (WINAPI* attach_shader)(unsigned, unsigned) = nullptr;
    void (WINAPI* link_program)(unsigned) = nullptr;
    void (WINAPI* get_program_iv)(unsigned, unsigned, int*) = nullptr;
    void (WINAPI* use_program)(unsigned) = nullptr;
    int (WINAPI* uniform_location)(unsigned, const char*) = nullptr;
    void (WINAPI* uniform4f)(int, float, float, float, float) = nullptr;
    void (WINAPI* uniform2f)(int, float, float) = nullptr;
    void (WINAPI* gen_buffers)(int, unsigned*) = nullptr;
    void (WINAPI* bind_buffer)(unsigned, unsigned) = nullptr;
    void (WINAPI* buffer_data)(unsigned, long long, const void*, unsigned) = nullptr;
    void (WINAPI* attrib_pointer)(unsigned, int, unsigned, unsigned char, long long, const void*) = nullptr;
    void (WINAPI* enable_attrib)(unsigned) = nullptr;
    void (WINAPI* disable_attrib)(unsigned) = nullptr;
    void (WINAPI* draw_arrays)(unsigned, int, int) = nullptr;
    void (WINAPI* gen_vertex_arrays)(int, unsigned*) = nullptr;
    void (WINAPI* bind_vertex_array)(unsigned) = nullptr;
    void (WINAPI* blend_func_separate)(unsigned, unsigned, unsigned, unsigned) = nullptr;
    void (WINAPI* get_integerv)(unsigned, int*) = nullptr;
    unsigned char (WINAPI* is_enabled)(unsigned) = nullptr;
    void (WINAPI* enable)(unsigned) = nullptr;
    void (WINAPI* disable)(unsigned) = nullptr;
    void (WINAPI* viewport)(int, int, int, int) = nullptr;
    void (WINAPI* blend_func)(unsigned, unsigned) = nullptr;
    void (WINAPI* uniform1i)(int, int) = nullptr;
    void (WINAPI* uniform1f)(int, float) = nullptr;
    void (WINAPI* bind_framebuffer)(unsigned, unsigned) = nullptr;
    void (WINAPI* read_buffer)(unsigned) = nullptr;
    void (WINAPI* gen_textures)(int, unsigned*) = nullptr;
    void (WINAPI* active_texture)(unsigned) = nullptr;
    void (WINAPI* bind_texture)(unsigned, unsigned) = nullptr;
    void (WINAPI* tex_parameteri)(unsigned, unsigned, int) = nullptr;
    void (WINAPI* copy_tex_image_2d)(unsigned, int, unsigned, int, int, int, int, int) = nullptr;
    void (WINAPI* copy_tex_sub_image_2d)(unsigned, int, int, int, int, int, int, int) = nullptr;
    unsigned (WINAPI* get_error)() = nullptr;
};

inline Api g_base;

struct GlState {
    Api api{};
    bool ready = false;
    bool dead = false;
    bool logged = false;
    unsigned program = 0;
    unsigned vbo = 0;
    unsigned vao = 0;
    int u_scale = -1;
    int u_offset = -1;
    int u_color = -1;
    unsigned glow_program = 0;
    int u_glow_scale = -1;
    int u_glow_offset = -1;
    int u_glow_center = -1;
    int u_glow_size = -1;
    int u_glow_color = -1;
    int u_glow_scene = -1;
    int u_glow_gain = -1;
    unsigned glow_tex = 0;
    int glow_tex_w = 0;
    int glow_tex_h = 0;
    bool glow_copy_failed = false;
    bool glow_logged = false;
};

inline std::unordered_map<HGLRC, GlState> g_states;

constexpr const char* vs_src =
    "#version 330 core\n"
    "layout(location = 0) in vec2 a_pos;\n"
    "uniform vec2 u_scale;\n"
    "uniform vec2 u_offset;\n"
    "void main() { gl_Position = vec4(a_pos * u_scale + u_offset, 0.0, 1.0); }\n";

constexpr const char* fs_src =
    "#version 330 core\n"
    "uniform vec4 u_color;\n"
    "out vec4 frag_color;\n"
    "void main() { frag_color = u_color; }\n";

constexpr const char* glow_fs_src =
    "#version 330 core\n"
    "uniform sampler2D u_scene;\n"
    "uniform vec2 u_center;\n"
    "uniform vec2 u_size;\n"
    "uniform float u_gain;\n"
    "uniform vec4 u_color;\n"
    "out vec4 frag_color;\n"
    "void main() {\n"
    "    vec2 d = gl_FragCoord.xy - u_center;\n"
    "    d.x *= u_size.y / u_size.x;\n"
    "    float r = length(d) / (0.85 * max(u_size.x, u_size.y));\n"
    "    float a = clamp(1.0 - r, 0.0, 1.0);\n"
    "    a *= a;\n"
    "    float tint = u_color.a * a;\n"
    "    if (u_gain > 0.0) {\n"
    "        vec3 scene = texture(u_scene, gl_FragCoord.xy / u_size).rgb;\n"
    "        frag_color = vec4(scene * (1.0 + u_gain * a) + u_color.rgb * tint, 1.0);\n"
    "    } else {\n"
    "        frag_color = vec4(u_color.rgb, tint);\n"
    "    }\n"
    "}\n";

inline bool resolve_base() {
    const HMODULE gl32 = GetModuleHandleW(L"opengl32.dll");
    if (!gl32) return false;
    if (g_base.get_integerv) return true;
    g_base.current_context = reinterpret_cast<HGLRC (WINAPI*)()>(GetProcAddress(gl32, "wglGetCurrentContext"));
    g_base.get_integerv = reinterpret_cast<void (WINAPI*)(unsigned, int*)>(GetProcAddress(gl32, "glGetIntegerv"));
    g_base.is_enabled = reinterpret_cast<unsigned char (WINAPI*)(unsigned)>(GetProcAddress(gl32, "glIsEnabled"));
    g_base.enable = reinterpret_cast<void (WINAPI*)(unsigned)>(GetProcAddress(gl32, "glEnable"));
    g_base.disable = reinterpret_cast<void (WINAPI*)(unsigned)>(GetProcAddress(gl32, "glDisable"));
    g_base.viewport = reinterpret_cast<void (WINAPI*)(int, int, int, int)>(GetProcAddress(gl32, "glViewport"));
    g_base.blend_func = reinterpret_cast<void (WINAPI*)(unsigned, unsigned)>(GetProcAddress(gl32, "glBlendFunc"));
    return g_base.current_context && g_base.get_integerv && g_base.is_enabled &&
           g_base.enable && g_base.disable && g_base.viewport && g_base.blend_func;
}

inline bool compile_shader(const Api& api, unsigned type, const char* src, unsigned& out) {
    out = api.create_shader(type);
    if (!out) return false;
    const char* parts[1] = {src};
    api.shader_source(out, 1, parts, nullptr);
    api.compile_shader(out);
    int ok = 0;
    api.get_shader_iv(out, compile_status, &ok);
    return ok != 0;
}

inline void init_state(HGLRC, GlState& st) {
    st.api = g_base;
    const HMODULE gl32 = GetModuleHandleW(L"opengl32.dll");
    if (!gl32) { st.dead = true; return; }
    auto wgl_get_proc = reinterpret_cast<FARPROC (WINAPI*)(LPCSTR)>(GetProcAddress(gl32, "wglGetProcAddress"));
    if (!wgl_get_proc) { st.dead = true; return; }

    st.api.create_shader = reinterpret_cast<unsigned (WINAPI*)(unsigned)>(wgl_get_proc("glCreateShader"));
    st.api.shader_source = reinterpret_cast<void (WINAPI*)(unsigned, int, const char* const*, const int*)>(wgl_get_proc("glShaderSource"));
    st.api.compile_shader = reinterpret_cast<void (WINAPI*)(unsigned)>(wgl_get_proc("glCompileShader"));
    st.api.get_shader_iv = reinterpret_cast<void (WINAPI*)(unsigned, unsigned, int*)>(wgl_get_proc("glGetShaderiv"));
    st.api.create_program = reinterpret_cast<unsigned (WINAPI*)()>(wgl_get_proc("glCreateProgram"));
    st.api.attach_shader = reinterpret_cast<void (WINAPI*)(unsigned, unsigned)>(wgl_get_proc("glAttachShader"));
    st.api.link_program = reinterpret_cast<void (WINAPI*)(unsigned)>(wgl_get_proc("glLinkProgram"));
    st.api.get_program_iv = reinterpret_cast<void (WINAPI*)(unsigned, unsigned, int*)>(wgl_get_proc("glGetProgramiv"));
    st.api.use_program = reinterpret_cast<void (WINAPI*)(unsigned)>(wgl_get_proc("glUseProgram"));
    st.api.uniform_location = reinterpret_cast<int (WINAPI*)(unsigned, const char*)>(wgl_get_proc("glGetUniformLocation"));
    st.api.uniform4f = reinterpret_cast<void (WINAPI*)(int, float, float, float, float)>(wgl_get_proc("glUniform4f"));
    st.api.uniform2f = reinterpret_cast<void (WINAPI*)(int, float, float)>(wgl_get_proc("glUniform2f"));
    st.api.gen_buffers = reinterpret_cast<void (WINAPI*)(int, unsigned*)>(wgl_get_proc("glGenBuffers"));
    st.api.bind_buffer = reinterpret_cast<void (WINAPI*)(unsigned, unsigned)>(wgl_get_proc("glBindBuffer"));
    st.api.buffer_data = reinterpret_cast<void (WINAPI*)(unsigned, long long, const void*, unsigned)>(wgl_get_proc("glBufferData"));
    st.api.attrib_pointer = reinterpret_cast<void (WINAPI*)(unsigned, int, unsigned, unsigned char, long long, const void*)>(wgl_get_proc("glVertexAttribPointer"));
    st.api.enable_attrib = reinterpret_cast<void (WINAPI*)(unsigned)>(wgl_get_proc("glEnableVertexAttribArray"));
    st.api.disable_attrib = reinterpret_cast<void (WINAPI*)(unsigned)>(wgl_get_proc("glDisableVertexAttribArray"));
    st.api.draw_arrays = reinterpret_cast<void (WINAPI*)(unsigned, int, int)>(wgl_get_proc("glDrawArrays"));
    st.api.gen_vertex_arrays = reinterpret_cast<void (WINAPI*)(int, unsigned*)>(wgl_get_proc("glGenVertexArrays"));
    st.api.bind_vertex_array = reinterpret_cast<void (WINAPI*)(unsigned)>(wgl_get_proc("glBindVertexArray"));
    st.api.blend_func_separate = reinterpret_cast<void (WINAPI*)(unsigned, unsigned, unsigned, unsigned)>(wgl_get_proc("glBlendFuncSeparate"));
    st.api.uniform1i = reinterpret_cast<void (WINAPI*)(int, int)>(wgl_get_proc("glUniform1i"));
    st.api.uniform1f = reinterpret_cast<void (WINAPI*)(int, float)>(wgl_get_proc("glUniform1f"));
    st.api.bind_framebuffer = reinterpret_cast<void (WINAPI*)(unsigned, unsigned)>(wgl_get_proc("glBindFramebuffer"));
    st.api.read_buffer = reinterpret_cast<void (WINAPI*)(unsigned)>(wgl_get_proc("glReadBuffer"));
    st.api.gen_textures = reinterpret_cast<void (WINAPI*)(int, unsigned*)>(wgl_get_proc("glGenTextures"));
    st.api.active_texture = reinterpret_cast<void (WINAPI*)(unsigned)>(wgl_get_proc("glActiveTexture"));
    st.api.bind_texture = reinterpret_cast<void (WINAPI*)(unsigned, unsigned)>(wgl_get_proc("glBindTexture"));
    st.api.tex_parameteri = reinterpret_cast<void (WINAPI*)(unsigned, unsigned, int)>(wgl_get_proc("glTexParameteri"));
    st.api.copy_tex_image_2d = reinterpret_cast<void (WINAPI*)(unsigned, int, unsigned, int, int, int, int, int)>(wgl_get_proc("glCopyTexImage2D"));
    st.api.copy_tex_sub_image_2d = reinterpret_cast<void (WINAPI*)(unsigned, int, int, int, int, int, int, int)>(wgl_get_proc("glCopyTexSubImage2D"));
    st.api.get_error = reinterpret_cast<unsigned (WINAPI*)()>(wgl_get_proc("glGetError"));
    if (!st.api.gen_vertex_arrays || !st.api.bind_vertex_array) {
        st.api.gen_vertex_arrays = reinterpret_cast<void (WINAPI*)(int, unsigned*)>(wgl_get_proc("glGenVertexArraysARB"));
        st.api.bind_vertex_array = reinterpret_cast<void (WINAPI*)(unsigned)>(wgl_get_proc("glBindVertexArrayARB"));
    }

    if (!st.api.create_shader || !st.api.shader_source || !st.api.compile_shader || !st.api.get_shader_iv ||
        !st.api.create_program || !st.api.attach_shader || !st.api.link_program || !st.api.get_program_iv ||
        !st.api.use_program || !st.api.uniform_location || !st.api.uniform4f || !st.api.uniform2f ||
        !st.api.gen_buffers || !st.api.bind_buffer || !st.api.buffer_data || !st.api.attrib_pointer ||
        !st.api.enable_attrib || !st.api.disable_attrib || !st.api.draw_arrays) {
        st.dead = true;
        if (g_log) g_log->write("overlay: GL entry points missing on this context");
        return;
    }

    unsigned vs = 0;
    unsigned fs = 0;
    if (!compile_shader(st.api, vertex_shader, vs_src, vs) ||
        !compile_shader(st.api, fragment_shader, fs_src, fs)) {
        st.dead = true;
        if (g_log) g_log->write("overlay: shader compile failed on this context");
        return;
    }
    const unsigned prog = st.api.create_program();
    if (!prog) { st.dead = true; return; }
    st.api.attach_shader(prog, vs);
    st.api.attach_shader(prog, fs);
    st.api.link_program(prog);
    int linked = 0;
    st.api.get_program_iv(prog, link_status, &linked);
    if (!linked) {
        st.dead = true;
        if (g_log) g_log->write("overlay: program link failed on this context");
        return;
    }
    st.program = prog;
    st.u_scale = st.api.uniform_location(prog, "u_scale");
    st.u_offset = st.api.uniform_location(prog, "u_offset");
    st.u_color = st.api.uniform_location(prog, "u_color");
    if (st.u_scale < 0 || st.u_offset < 0 || st.u_color < 0) { st.dead = true; return; }

    st.api.gen_buffers(1, &st.vbo);
    if (!st.vbo) { st.dead = true; return; }
    if (st.api.gen_vertex_arrays && st.api.bind_vertex_array) st.api.gen_vertex_arrays(1, &st.vao);
    if (st.vao) {
        st.api.bind_vertex_array(st.vao);
        st.api.bind_buffer(array_buffer, st.vbo);
        st.api.attrib_pointer(0, 2, float_type, 0, 8, nullptr);
        st.api.enable_attrib(0);
        st.api.bind_vertex_array(0);
    }

    unsigned gvs = 0;
    unsigned gfs = 0;
    if (compile_shader(st.api, vertex_shader, vs_src, gvs) &&
        compile_shader(st.api, fragment_shader, glow_fs_src, gfs)) {
        const unsigned glow = st.api.create_program();
        if (glow) {
            st.api.attach_shader(glow, gvs);
            st.api.attach_shader(glow, gfs);
            st.api.link_program(glow);
            int glow_linked = 0;
            st.api.get_program_iv(glow, link_status, &glow_linked);
            if (glow_linked) {
                st.glow_program = glow;
                st.u_glow_scale = st.api.uniform_location(glow, "u_scale");
                st.u_glow_offset = st.api.uniform_location(glow, "u_offset");
                st.u_glow_center = st.api.uniform_location(glow, "u_center");
                st.u_glow_size = st.api.uniform_location(glow, "u_size");
                st.u_glow_color = st.api.uniform_location(glow, "u_color");
                st.u_glow_scene = st.api.uniform_location(glow, "u_scene");
                st.u_glow_gain = st.api.uniform_location(glow, "u_gain");
                if (st.u_glow_scale < 0 || st.u_glow_offset < 0 || st.u_glow_center < 0 ||
                    st.u_glow_size < 0 || st.u_glow_color < 0 || st.u_glow_scene < 0 || st.u_glow_gain < 0) {
                    st.glow_program = 0;
                }
            }
            if (st.glow_program && st.api.uniform1i && st.api.uniform1f && st.api.read_buffer && st.api.gen_textures && st.api.active_texture &&
                st.api.bind_texture && st.api.tex_parameteri && st.api.copy_tex_image_2d &&
                st.api.copy_tex_sub_image_2d && st.api.get_error) {
                st.api.gen_textures(1, &st.glow_tex);
                if (st.glow_tex) {
                    st.api.active_texture(texture0);
                    st.api.bind_texture(texture_2d, st.glow_tex);
                    st.api.tex_parameteri(texture_2d, min_filter, static_cast<int>(nearest));
                    st.api.tex_parameteri(texture_2d, mag_filter, static_cast<int>(nearest));
                    st.api.tex_parameteri(texture_2d, wrap_s, static_cast<int>(clamp_to_edge));
                    st.api.tex_parameteri(texture_2d, wrap_t, static_cast<int>(clamp_to_edge));
                    st.api.bind_texture(texture_2d, 0);
                }
            }
        }
    }
    if (!st.glow_program && g_log) g_log->write("overlay: glow shader unavailable on this context");

    st.ready = true;
    if (g_log && !st.logged) {
        st.logged = true;
        g_log->write("overlay: GL state ready");
    }
}

struct Quad {
    float x, y, w, h, r, g, b, a;
};

inline void draw_quads(GlState& st, const Quad* quads, int count, int view_w, int view_h) {
    const Api& api = st.api;
    int prev_prog = 0;
    int prev_array = 0;
    int prev_vao = 0;
    int prev_view[4] = {};
    int prev_src_rgb = 0;
    int prev_dst_rgb = 0;
    int prev_src_alpha = 0;
    int prev_dst_alpha = 0;
    const bool prev_blend_on = api.is_enabled(blend) != 0;
    const bool prev_depth_on = api.is_enabled(depth_test) != 0;
    const bool prev_scissor_on = api.is_enabled(scissor_test) != 0;
    const bool prev_cull_on = api.is_enabled(cull_face) != 0;
    api.get_integerv(current_program, &prev_prog);
    api.get_integerv(array_buffer_binding, &prev_array);
    if (api.bind_vertex_array) api.get_integerv(vertex_array_binding, &prev_vao);
    api.get_integerv(viewport_enum, prev_view);
    api.get_integerv(blend_src_rgb, &prev_src_rgb);
    api.get_integerv(blend_dst_rgb, &prev_dst_rgb);
    api.get_integerv(blend_src_alpha, &prev_src_alpha);
    api.get_integerv(blend_dst_alpha, &prev_dst_alpha);

    api.disable(depth_test);
    api.disable(scissor_test);
    api.disable(cull_face);
    api.enable(blend);
    api.blend_func(src_alpha, one_minus_src_alpha);
    api.viewport(0, 0, view_w, view_h);
    api.use_program(st.program);
    api.uniform2f(st.u_scale, 2.0f / static_cast<float>(view_w), -2.0f / static_cast<float>(view_h));
    api.uniform2f(st.u_offset, -1.0f, 1.0f);
    if (st.vao) api.bind_vertex_array(st.vao);
    api.bind_buffer(array_buffer, st.vbo);

    const int n = count > 20 ? 20 : count;
    float verts[20][4][2];
    for (int i = 0; i < n; ++i) {
        const Quad& q = quads[i];
        verts[i][0][0] = q.x;
        verts[i][0][1] = q.y;
        verts[i][1][0] = q.x + q.w;
        verts[i][1][1] = q.y;
        verts[i][2][0] = q.x;
        verts[i][2][1] = q.y + q.h;
        verts[i][3][0] = q.x + q.w;
        verts[i][3][1] = q.y + q.h;
    }
    api.buffer_data(array_buffer, static_cast<long long>(sizeof(verts[0]) * n), verts, stream_draw);
    if (!st.vao) {
        api.attrib_pointer(0, 2, float_type, 0, 8, nullptr);
        api.enable_attrib(0);
    }
    for (int i = 0; i < n; ++i) {
        api.uniform4f(st.u_color, quads[i].r, quads[i].g, quads[i].b, quads[i].a);
        api.draw_arrays(triangle_strip, i * 4, 4);
    }

    if (!st.vao) api.disable_attrib(0);
    api.bind_buffer(array_buffer, static_cast<unsigned>(prev_array));
    if (api.bind_vertex_array) api.bind_vertex_array(static_cast<unsigned>(prev_vao));
    api.use_program(static_cast<unsigned>(prev_prog));
    api.viewport(prev_view[0], prev_view[1], prev_view[2], prev_view[3]);
    if (api.blend_func_separate) {
        api.blend_func_separate(static_cast<unsigned>(prev_src_rgb), static_cast<unsigned>(prev_dst_rgb),
                                static_cast<unsigned>(prev_src_alpha), static_cast<unsigned>(prev_dst_alpha));
    } else {
        api.blend_func(static_cast<unsigned>(prev_src_rgb), static_cast<unsigned>(prev_dst_rgb));
    }
    if (prev_blend_on) api.enable(blend); else api.disable(blend);
    if (prev_depth_on) api.enable(depth_test); else api.disable(depth_test);
    if (prev_scissor_on) api.enable(scissor_test); else api.disable(scissor_test);
    if (prev_cull_on) api.enable(cull_face); else api.disable(cull_face);
}

// Copies the finished frame to a texture and redraws it brightened near the
// screen centre, so dark detail becomes visible instead of being tinted.
// Falls back to a plain additive glow if the copy is not possible.
// Leaves the scene texture bound on unit 0 for the draw that follows.
inline bool refresh_scene(GlState& st, int view_w, int view_h) {
    const Api& api = st.api;
    api.get_error();
    api.read_buffer(back);
    api.active_texture(texture0);
    api.bind_texture(texture_2d, st.glow_tex);
    if (st.glow_tex_w != view_w || st.glow_tex_h != view_h) {
        api.copy_tex_image_2d(texture_2d, 0, rgba, 0, 0, view_w, view_h, 0);
    } else {
        api.copy_tex_sub_image_2d(texture_2d, 0, 0, 0, 0, 0, view_w, view_h);
    }
    if (api.get_error() != 0) {
        api.bind_texture(texture_2d, 0);
        return false;
    }
    st.glow_tex_w = view_w;
    st.glow_tex_h = view_h;
    return true;
}

inline void draw_glow(GlState& st, int view_w, int view_h, float strength, ULONGLONG now) {
    if (!st.glow_program || !st.glow_tex) return;
    const Api& api = st.api;
    int prev_prog = 0;
    int prev_array = 0;
    int prev_vao = 0;
    int prev_draw_fb = 0;
    int prev_read_fb = 0;
    int prev_read_buffer = 0;
    int prev_active_tex = 0;
    int prev_tex = 0;
    int prev_view[4] = {};
    int prev_src_rgb = 0;
    int prev_dst_rgb = 0;
    int prev_src_alpha = 0;
    int prev_dst_alpha = 0;
    const bool prev_blend_on = api.is_enabled(blend) != 0;
    const bool prev_depth_on = api.is_enabled(depth_test) != 0;
    const bool prev_scissor_on = api.is_enabled(scissor_test) != 0;
    const bool prev_cull_on = api.is_enabled(cull_face) != 0;
    api.get_integerv(current_program, &prev_prog);
    api.get_integerv(array_buffer_binding, &prev_array);
    if (api.bind_vertex_array) api.get_integerv(vertex_array_binding, &prev_vao);
    if (api.bind_framebuffer) {
        api.get_integerv(draw_framebuffer_binding, &prev_draw_fb);
        api.get_integerv(read_framebuffer_binding, &prev_read_fb);
    }
    api.get_integerv(active_texture_enum, &prev_active_tex);
    api.active_texture(texture0);
    api.get_integerv(texture_binding_2d, &prev_tex);
    api.active_texture(static_cast<unsigned>(prev_active_tex));
    api.get_integerv(viewport_enum, prev_view);
    api.get_integerv(blend_src_rgb, &prev_src_rgb);
    api.get_integerv(blend_dst_rgb, &prev_dst_rgb);
    api.get_integerv(blend_src_alpha, &prev_src_alpha);
    api.get_integerv(blend_dst_alpha, &prev_dst_alpha);

    bool scene = false;
    if (!st.glow_copy_failed) {
        if (api.bind_framebuffer) {
            api.bind_framebuffer(framebuffer, 0);
            api.get_integerv(read_buffer_enum, &prev_read_buffer);
        }
        scene = refresh_scene(st, view_w, view_h);
        if (api.bind_framebuffer) {
            api.read_buffer(static_cast<unsigned>(prev_read_buffer));
            api.bind_framebuffer(read_framebuffer, static_cast<unsigned>(prev_read_fb));
            api.bind_framebuffer(draw_framebuffer, static_cast<unsigned>(prev_draw_fb));
        }
        if (!scene) {
            st.glow_copy_failed = true;
            if (g_log) g_log->write("overlay: scene copy unavailable; light falls back to additive glow");
        } else if (!st.glow_logged) {
            st.glow_logged = true;
            if (g_log) g_log->write("overlay: light is brightening the copied scene");
        }
    }

    api.disable(depth_test);
    api.disable(scissor_test);
    api.disable(cull_face);
    if (scene) {
        api.disable(blend);
    } else {
        api.enable(blend);
        api.blend_func(src_alpha, one);
    }
    api.viewport(0, 0, view_w, view_h);
    api.use_program(st.glow_program);

    const float t = static_cast<float>(now % 1000000) * 0.001f;
    const float wobble = std::clamp(0.94f + 0.05f * std::sin(t * 4.7f) + 0.03f * std::sin(t * 11.3f), 0.80f, 1.0f);
    const float amount = std::clamp(strength, 0.0f, 1.0f) * wobble;
    api.uniform1i(st.u_glow_scene, 0);
    api.uniform2f(st.u_glow_scale, 1.0f, 1.0f);
    api.uniform2f(st.u_glow_offset, 0.0f, 0.0f);
    api.uniform2f(st.u_glow_center, static_cast<float>(view_w) * 0.5f, static_cast<float>(view_h) * 0.5f);
    api.uniform2f(st.u_glow_size, static_cast<float>(view_w), static_cast<float>(view_h));
    if (scene) {
        api.uniform1f(st.u_glow_gain, 3.0f * amount);
        api.uniform4f(st.u_glow_color, 1.0f, 0.80f, 0.50f, 0.10f * amount);
    } else {
        api.uniform1f(st.u_glow_gain, 0.0f);
        api.uniform4f(st.u_glow_color, 1.0f, 0.80f, 0.50f, 0.45f * amount);
    }

    if (st.vao) api.bind_vertex_array(st.vao);
    api.bind_buffer(array_buffer, st.vbo);
    const float verts[4][2] = {{-1.0f, -1.0f}, {1.0f, -1.0f}, {-1.0f, 1.0f}, {1.0f, 1.0f}};
    api.buffer_data(array_buffer, sizeof(verts), verts, stream_draw);
    if (!st.vao) {
        api.attrib_pointer(0, 2, float_type, 0, 8, nullptr);
        api.enable_attrib(0);
    }
    api.draw_arrays(triangle_strip, 0, 4);

    if (!st.vao) api.disable_attrib(0);
    api.bind_buffer(array_buffer, static_cast<unsigned>(prev_array));
    if (api.bind_vertex_array) api.bind_vertex_array(static_cast<unsigned>(prev_vao));
    api.active_texture(texture0);
    api.bind_texture(texture_2d, static_cast<unsigned>(prev_tex));
    api.active_texture(static_cast<unsigned>(prev_active_tex));
    api.use_program(static_cast<unsigned>(prev_prog));
    api.viewport(prev_view[0], prev_view[1], prev_view[2], prev_view[3]);
    if (api.blend_func_separate) {
        api.blend_func_separate(static_cast<unsigned>(prev_src_rgb), static_cast<unsigned>(prev_dst_rgb),
                                static_cast<unsigned>(prev_src_alpha), static_cast<unsigned>(prev_dst_alpha));
    } else {
        api.blend_func(static_cast<unsigned>(prev_src_rgb), static_cast<unsigned>(prev_dst_rgb));
    }
    if (prev_blend_on) api.enable(blend); else api.disable(blend);
    if (prev_depth_on) api.enable(depth_test); else api.disable(depth_test);
    if (prev_scissor_on) api.enable(scissor_test); else api.disable(scissor_test);
    if (prev_cull_on) api.enable(cull_face); else api.disable(cull_face);
}

inline int compose_button(Quad* quads, int x, int y, int size, float red, float blue, ULONGLONG now) {
    const Config& cfg = *g_cfg;
    const ULONGLONG last = g_shared->last_cast.load(std::memory_order_relaxed);
    const bool dead = red <= cfg.dead_threshold;
    const bool full = red >= cfg.red_max - 0.00001f;
    const bool low_focus = blue + 0.000001f < cfg.focus_cost;
    const bool focus_blocked = cfg.partial_cast ? blue <= 0.000001f : low_focus;
    bool cooling = false;
    if (cfg.cooldown_ms > 0 && last != 0) cooling = now - last < static_cast<ULONGLONG>(cfg.cooldown_ms);
    const bool flash = last != 0 && now - last < 200;

    int n = 0;
    auto push = [&](float qx, float qy, float qw, float qh, float r, float g, float b, float a) {
        if (n < 20) quads[n++] = {qx, qy, qw, qh, r, g, b, a};
    };

    const float fs = static_cast<float>(size);
    const float fx = static_cast<float>(x);
    const float fy = static_cast<float>(y);
    const float bw = std::max(2.0f, fs * 0.05f);

    push(fx, fy, fs, fs, 0.06f, 0.07f, 0.09f, 0.85f);

    const float p = std::max(3.0f, fs * 0.12f);
    const float fh = std::max(3.0f, fs * 0.09f);
    const float fw = fs - 2.0f * p;
    const float fyc = fy + fs - p - fh;
    push(fx + p, fyc, fw, fh, 0.10f, 0.14f, 0.22f, 0.85f);
    const float frac = std::clamp(blue, 0.0f, 1.0f);
    if (frac > 0.0f) push(fx + p, fyc, fw * frac, fh, 0.25f, 0.55f, 0.95f, 0.95f);

    const float bar = std::max(4.0f, fs * 0.16f);
    const float arm = fs * 0.42f;
    const float cr = dead ? 0.45f : 0.92f;
    const float cg = dead ? 0.45f : 0.95f;
    const float cb = dead ? 0.45f : 0.92f;
    push(fx + fs * 0.5f - bar * 0.5f, fy + fs * 0.5f - arm, bar, arm * 2.0f, cr, cg, cb, 0.95f);
    push(fx + fs * 0.5f - arm, fy + fs * 0.5f - bar * 0.5f, arm * 2.0f, bar, cr, cg, cb, 0.95f);

    if (cooling) {
        const float cfrac = 1.0f - static_cast<float>(now - last) / static_cast<float>(cfg.cooldown_ms);
        if (cfrac > 0.0f) push(fx + bw, fy + bw, fs - 2.0f * bw, (fs - 2.0f * bw) * cfrac, 0.55f, 0.55f, 0.60f, 0.35f);
    }
    if (dead) push(fx, fy, fs, fs, 0.40f, 0.05f, 0.05f, 0.30f);
    else if (full) push(fx, fy, fs, fs, 0.50f, 0.50f, 0.50f, 0.22f);
    else if (focus_blocked) push(fx, fy, fs, fs, 0.30f, 0.30f, 0.30f, 0.15f);
    if (flash) push(fx, fy, fs, fs, 0.35f, 0.95f, 0.45f, 0.20f);

    float br, bgn, bbl, ba;
    if (dead) { br = 0.55f; bgn = 0.10f; bbl = 0.10f; ba = 0.95f; }
    else if (full) { br = 0.45f; bgn = 0.45f; bbl = 0.48f; ba = 0.90f; }
    else if (low_focus) { br = 0.75f; bgn = 0.45f; bbl = 0.15f; ba = 0.90f; }
    else if (cooling) { br = 0.35f; bgn = 0.38f; bbl = 0.45f; ba = 0.90f; }
    else { br = 0.62f; bgn = 0.85f; bbl = 0.58f; ba = 0.95f; }
    push(fx, fy, fs, bw, br, bgn, bbl, ba);
    push(fx, fy + fs - bw, fs, bw, br, bgn, bbl, ba);
    push(fx, fy, bw, fs, br, bgn, bbl, ba);
    push(fx + fs - bw, fy, bw, fs, br, bgn, bbl, ba);
    return n;
}

inline int compose_light_button(Quad* quads, int x, int y, int size, float red, float blue, bool active, ULONGLONG now) {
    const Config& cfg = *g_cfg;
    const bool dead = red <= cfg.dead_threshold;
    const bool low_focus = blue + 0.000001f < cfg.light_focus_cost;
    const bool focus_blocked = cfg.partial_cast ? blue <= 0.000001f : low_focus;
    const ULONGLONG last = g_shared->last_light_cast.load(std::memory_order_relaxed);
    const bool flash = last != 0 && now - last < 200;

    int n = 0;
    auto push = [&](float qx, float qy, float qw, float qh, float r, float g, float b, float a) {
        if (n < 20) quads[n++] = {qx, qy, qw, qh, r, g, b, a};
    };

    const float fs = static_cast<float>(size);
    const float fx = static_cast<float>(x);
    const float fy = static_cast<float>(y);
    const float bw = std::max(2.0f, fs * 0.05f);

    push(fx, fy, fs, fs, 0.06f, 0.07f, 0.09f, 0.85f);

    const float p = std::max(3.0f, fs * 0.12f);
    const float fh = std::max(3.0f, fs * 0.09f);
    const float fw = fs - 2.0f * p;
    const float fyc = fy + fs - p - fh;
    push(fx + p, fyc, fw, fh, 0.10f, 0.14f, 0.22f, 0.85f);
    const float frac = std::clamp(blue, 0.0f, 1.0f);
    if (frac > 0.0f) push(fx + p, fyc, fw * frac, fh, 0.25f, 0.55f, 0.95f, 0.95f);

    const float inset = fs * 0.28f;
    const float lw = std::max(2.0f, fs * 0.07f);
    float lr, lg, lb;
    if (dead) { lr = 0.45f; lg = 0.45f; lb = 0.45f; }
    else if (active) { lr = 0.95f; lg = 0.75f; lb = 0.35f; }
    else { lr = 0.55f; lg = 0.50f; lb = 0.42f; }
    push(fx + inset, fy + inset, fs - 2.0f * inset, lw, lr, lg, lb, 0.95f);
    push(fx + inset, fy + fs - inset - lw, fs - 2.0f * inset, lw, lr, lg, lb, 0.95f);
    push(fx + inset, fy + inset, lw, fs - 2.0f * inset, lr, lg, lb, 0.95f);
    push(fx + fs - inset - lw, fy + inset, lw, fs - 2.0f * inset, lr, lg, lb, 0.95f);
    const float dot = fs * 0.14f;
    push(fx + fs * 0.5f - dot * 0.5f, fy + fs * 0.5f - dot * 0.5f, dot, dot, lr, lg, lb * 0.6f, 0.95f);

    if (dead) push(fx, fy, fs, fs, 0.40f, 0.05f, 0.05f, 0.30f);
    else if (active) push(fx, fy, fs, fs, 0.85f, 0.60f, 0.20f, 0.16f);
    else if (focus_blocked) push(fx, fy, fs, fs, 0.30f, 0.30f, 0.30f, 0.15f);
    if (flash) push(fx, fy, fs, fs, 0.95f, 0.80f, 0.35f, 0.25f);

    float br, bgn, bbl, ba;
    if (dead) { br = 0.55f; bgn = 0.10f; bbl = 0.10f; ba = 0.95f; }
    else if (active) { br = 0.90f; bgn = 0.62f; bbl = 0.22f; ba = 0.95f; }
    else if (low_focus) { br = 0.75f; bgn = 0.45f; bbl = 0.15f; ba = 0.90f; }
    else { br = 0.55f; bgn = 0.47f; bbl = 0.38f; ba = 0.95f; }
    push(fx, fy, fs, bw, br, bgn, bbl, ba);
    push(fx, fy + fs - bw, fs, bw, br, bgn, bbl, ba);
    push(fx, fy, bw, fs, br, bgn, bbl, ba);
    push(fx + fs - bw, fy, bw, fs, br, bgn, bbl, ba);
    return n;
}

} // namespace gl

inline void publish_rect(int x, int y, int w, int h) {
    const uint64_t xy = static_cast<uint64_t>(static_cast<uint32_t>(x)) | (static_cast<uint64_t>(static_cast<uint32_t>(y)) << 32);
    const uint64_t wh = static_cast<uint64_t>(static_cast<uint32_t>(w)) | (static_cast<uint64_t>(static_cast<uint32_t>(h)) << 32);
    g_rect_xy.store(xy, std::memory_order_relaxed);
    g_rect_wh.store(wh, std::memory_order_relaxed);
}

inline void publish_rect2(int x, int y, int w, int h) {
    const uint64_t xy = static_cast<uint64_t>(static_cast<uint32_t>(x)) | (static_cast<uint64_t>(static_cast<uint32_t>(y)) << 32);
    const uint64_t wh = static_cast<uint64_t>(static_cast<uint32_t>(w)) | (static_cast<uint64_t>(static_cast<uint32_t>(h)) << 32);
    g_rect2_xy.store(xy, std::memory_order_relaxed);
    g_rect2_wh.store(wh, std::memory_order_relaxed);
}

inline void publish_none() {
    publish_rect(0, 0, 0, 0);
    publish_rect2(0, 0, 0, 0);
}

inline void draw_frame(HDC hdc) {
    const Config* cfg = g_cfg;
    Shared* shared = g_shared;
    if (!cfg || !shared || !cfg->overlay) return;
    if (!gl::resolve_base()) return;

    const HGLRC ctx = gl::g_base.current_context();
    HWND hwnd = ctx ? WindowFromDC(hdc) : nullptr;
    RECT rc{};
    if (!hwnd || !GetClientRect(hwnd, &rc) || rc.right < 160 || rc.bottom < 160) {
        publish_none();
        return;
    }

    const int size = cfg->overlay_size;
    const int x = rc.right - cfg->overlay_margin_x - size;
    const int y = rc.bottom - cfg->overlay_margin_y - size;
    if (x < 0 || y < 0) {
        publish_none();
        return;
    }
    const int light_mode = shared->light_mode.load(std::memory_order_relaxed);
    const bool show_light = light_mode != static_cast<int>(light::Mode::Off);
    const int light_x = x - size - 8;
    if (show_light && light_x < 0) {
        publish_none();
        return;
    }

    if (!shared->player_ok.load(std::memory_order_acquire)) {
        publish_none();
        return;
    }
    uintptr_t slot = 0;
    Layout layout{};
    {
        std::lock_guard<std::mutex> lock(shared->mu);
        slot = shared->slot;
        layout = shared->layout;
    }
    uint64_t player = 0;
    float red = 0.0f;
    float blue = 0.0f;
    const bool ok = read_mem(GetCurrentProcess(), slot, &player, sizeof(player)) && player != 0 &&
                    heal::valid_player(GetCurrentProcess(), static_cast<uintptr_t>(player), layout) &&
                    read_float(GetCurrentProcess(), static_cast<uintptr_t>(player) + layout.red, red) &&
                    read_float(GetCurrentProcess(), static_cast<uintptr_t>(player) + layout.blue, blue) &&
                    std::isfinite(red) && std::isfinite(blue);
    if (!ok) {
        publish_none();
        return;
    }

    auto it = gl::g_states.find(ctx);
    if (it == gl::g_states.end()) it = gl::g_states.emplace(ctx, gl::GlState{}).first;
    gl::GlState& st = it->second;
    if (st.dead) {
        publish_none();
        return;
    }
    if (!st.ready) {
        gl::init_state(ctx, st);
        if (!st.ready) {
            st.dead = true;
            publish_none();
            return;
        }
    }

    POINT corner{x, y};
    if (!ClientToScreen(hwnd, &corner)) return;
    publish_rect(corner.x, corner.y, size, size);
    if (show_light) publish_rect2(corner.x - size - 8, corner.y, size, size);
    else publish_rect2(0, 0, 0, 0);

    const ULONGLONG now = GetTickCount64();
    if (light_mode == static_cast<int>(light::Mode::Screen) &&
        shared->light_active.load(std::memory_order_relaxed)) {
        gl::draw_glow(st, rc.right, rc.bottom, cfg->light_glow, now);
    }

    gl::Quad quads[20];
    if (show_light) {
        const bool lit = shared->light_active.load(std::memory_order_relaxed);
        const int lcount = gl::compose_light_button(quads, light_x, y, size, red, blue, lit, now);
        gl::draw_quads(st, quads, lcount, rc.right, rc.bottom);
    }
    const int count = gl::compose_button(quads, x, y, size, red, blue, now);
    gl::draw_quads(st, quads, count, rc.right, rc.bottom);
}

inline BOOL WINAPI detour_swap(HDC hdc) {
    draw_frame(hdc);
    return g_real_swap ? g_real_swap(hdc) : FALSE;
}

inline void poll_install() {
    if (!g_cfg || !g_cfg->overlay) return;
    if (g_hook_installed.load() || g_hook_failed) return;
    const ULONGLONG now = GetTickCount64();
    if (g_last_install_poll != 0 && now - g_last_install_poll < 250) return;
    g_last_install_poll = now;
    if (!GetModuleHandleW(L"opengl32.dll")) return;

    MH_STATUS st = MH_Initialize();
    if (st != MH_OK && st != MH_ERROR_ALREADY_INITIALIZED) {
        g_hook_failed = true;
        if (g_log) g_log->write("overlay: MH_Initialize failed");
        return;
    }
    void* target = nullptr;
    st = MH_CreateHookApiEx(L"opengl32.dll", "wglSwapBuffers",
                            reinterpret_cast<LPVOID>(&detour_swap),
                            reinterpret_cast<LPVOID*>(&g_real_swap), &target);
    if (st != MH_OK || !target) {
        g_hook_failed = true;
        if (g_log) g_log->write("overlay: wglSwapBuffers hook create failed");
        return;
    }
    st = MH_EnableHook(target);
    if (st != MH_OK) {
        g_hook_failed = true;
        if (g_log) g_log->write("overlay: wglSwapBuffers hook enable failed");
        return;
    }
    g_hook_installed.store(true);
    if (g_log) g_log->write("overlay: wglSwapBuffers hooked");
}

inline bool game_foreground() {
    HWND hwnd = GetForegroundWindow();
    if (!hwnd) return false;
    DWORD pid = 0;
    GetWindowThreadProcessId(hwnd, &pid);
    return pid == GetCurrentProcessId();
}

inline LRESULT CALLBACK mouse_proc(int code, WPARAM wp, LPARAM lp) {
    if (code == HC_ACTION && (wp == WM_LBUTTONDOWN || wp == WM_LBUTTONUP)) {
        const auto* m = reinterpret_cast<const MSLLHOOKSTRUCT*>(lp);
        if ((m->flags & LLMHF_INJECTED) == 0 && game_foreground()) {
            const uint64_t xy = g_rect_xy.load(std::memory_order_relaxed);
            const uint64_t wh = g_rect_wh.load(std::memory_order_relaxed);
            const uint64_t xy2 = g_rect2_xy.load(std::memory_order_relaxed);
            const uint64_t wh2 = g_rect2_wh.load(std::memory_order_relaxed);
            const int left = static_cast<int>(xy & 0xffffffffu);
            const int top = static_cast<int>(xy >> 32);
            const int width = static_cast<int>(wh & 0xffffffffu);
            const int height = static_cast<int>(wh >> 32);
            const int left2 = static_cast<int>(xy2 & 0xffffffffu);
            const int top2 = static_cast<int>(xy2 >> 32);
            const int width2 = static_cast<int>(wh2 & 0xffffffffu);
            const int height2 = static_cast<int>(wh2 >> 32);
            const bool hit = width > 0 && height > 0 &&
                             m->pt.x >= left && m->pt.x < left + width &&
                             m->pt.y >= top && m->pt.y < top + height;
            const bool hit2 = width2 > 0 && height2 > 0 &&
                              m->pt.x >= left2 && m->pt.x < left2 + width2 &&
                              m->pt.y >= top2 && m->pt.y < top2 + height2;
            if (wp == WM_LBUTTONDOWN) {
                if (hit && g_shared) {
                    g_swallowed_down.store(true, std::memory_order_relaxed);
                    g_shared->pending_click.store(true, std::memory_order_relaxed);
                    return 1;
                }
                if (hit2 && g_shared) {
                    g_swallowed_down2.store(true, std::memory_order_relaxed);
                    g_shared->light_pending.store(true, std::memory_order_relaxed);
                    return 1;
                }
            } else {
                if (hit && g_swallowed_down.exchange(false, std::memory_order_relaxed)) return 1;
                if (hit2 && g_swallowed_down2.exchange(false, std::memory_order_relaxed)) return 1;
            }
        }
    }
    return CallNextHookEx(nullptr, code, wp, lp);
}

inline DWORD WINAPI mouse_thread(LPVOID) {
    const HHOOK hook = SetWindowsHookExW(WH_MOUSE_LL, mouse_proc, nullptr, 0);
    if (!hook) {
        if (g_log) g_log->write("overlay: mouse hook failed");
        return 0;
    }
    if (g_log) g_log->write("overlay: mouse hook active");
    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {}
    UnhookWindowsHookEx(hook);
    return 0;
}

inline void start(const Config* cfg, Shared* shared, Log* log) {
    g_cfg = cfg;
    g_shared = shared;
    g_log = log;
    if (cfg && cfg->overlay) {
        const HANDLE thread = CreateThread(nullptr, 0, mouse_thread, nullptr, 0, nullptr);
        if (thread) {
            g_mouse_tid = GetThreadId(thread);
            CloseHandle(thread);
        }
    }
}

inline void stop() {
    if (g_mouse_tid) PostThreadMessageW(g_mouse_tid, WM_QUIT, 0, 0);
}

} // namespace heal::overlay
