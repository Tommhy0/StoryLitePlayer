#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <GL/gl.h>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <stdexcept>
#include <string>

namespace ba::glwin {

// Keep the optional WGL path independent of any particular application loader.
// Never share entry points between contexts on different display adapters.
inline constexpr GLenum
    Texture0=0x84C0, ActiveTex=0x84E0, SamplerBinding=0x8919,
    ArrayBuffer=0x8892, ArrayBinding=0x8894, ElementBuffer=0x8893,
    DynamicDraw=0x88E8, VaoBinding=0x85B5, CurrentProgram=0x8B8D,
    VertexShader=0x8B31, FragmentShader=0x8B30,
    CompileStatus=0x8B81, LinkStatus=0x8B82,
    Framebuffer=0x8D40, DrawFramebuffer=0x8CA9, ReadFramebuffer=0x8CA8,
    DrawBinding=0x8CA6, ReadBinding=0x8CAA, FramebufferComplete=0x8CD5,
    Attachment0=0x8CE0, FramebufferSrgb=0x8DB9, RasterizerDiscard=0x8C89,
    ClampToEdge=0x812F, Srgb8Alpha8=0x8C43, R8=0x8229, Rgba16f=0x881A,
    Add=0x8006, EquationRgb=0x8009, EquationAlpha=0x883D,
    SrcRgb=0x80C9, SrcAlpha=0x80CB, DstRgb=0x80C8, DstAlpha=0x80CA,
    PackBuffer=0x88EB, UnpackBuffer=0x88EC, PackBinding=0x88ED, UnpackBinding=0x88EF;

template<class Function>
Function load(const char* symbol) {
    const auto p = wglGetProcAddress(symbol);
    auto n = reinterpret_cast<std::intptr_t>(p);
    if (n >= -1 && n <= 3)
        throw std::runtime_error(std::string("OpenGL 3.3 required, missing ") + symbol);
    return reinterpret_cast<Function>(p);
}

struct Api {
#define BA_PROC(result, name, ...) \
    result (APIENTRY *name)(__VA_ARGS__) = load<decltype(name)>("gl" #name)
    BA_PROC(GLuint,CreateShader,GLenum);
    BA_PROC(void,ShaderSource,GLuint,GLsizei,const char* const*,const GLint*);
    BA_PROC(void,CompileShader,GLuint);
    BA_PROC(void,GetShaderiv,GLuint,GLenum,GLint*);
    BA_PROC(void,GetShaderInfoLog,GLuint,GLsizei,GLsizei*,char*);
    BA_PROC(void,DeleteShader,GLuint);
    BA_PROC(GLuint,CreateProgram);
    BA_PROC(void,AttachShader,GLuint,GLuint);
    BA_PROC(void,LinkProgram,GLuint);
    BA_PROC(void,GetProgramiv,GLuint,GLenum,GLint*);
    BA_PROC(void,GetProgramInfoLog,GLuint,GLsizei,GLsizei*,char*);
    BA_PROC(void,UseProgram,GLuint);
    BA_PROC(void,DeleteProgram,GLuint);
    BA_PROC(GLint,GetUniformLocation,GLuint,const char*);
    BA_PROC(void,Uniform1i,GLint,GLint);
    BA_PROC(void,Uniform1f,GLint,GLfloat);
    BA_PROC(void,Uniform2f,GLint,GLfloat,GLfloat);
    BA_PROC(void,GenVertexArrays,GLsizei,GLuint*);
    BA_PROC(void,BindVertexArray,GLuint);
    BA_PROC(void,DeleteVertexArrays,GLsizei,const GLuint*);
    BA_PROC(void,GenBuffers,GLsizei,GLuint*);
    BA_PROC(void,BindBuffer,GLenum,GLuint);
    BA_PROC(void,BufferData,GLenum,std::ptrdiff_t,const void*,GLenum);
    BA_PROC(void,DeleteBuffers,GLsizei,const GLuint*);
    BA_PROC(void,VertexAttribPointer,GLuint,GLint,GLenum,GLboolean,GLsizei,const void*);
    BA_PROC(void,EnableVertexAttribArray,GLuint);
    BA_PROC(void,GenFramebuffers,GLsizei,GLuint*);
    BA_PROC(void,BindFramebuffer,GLenum,GLuint);
    BA_PROC(void,FramebufferTexture2D,GLenum,GLenum,GLenum,GLuint,GLint);
    BA_PROC(GLenum,CheckFramebufferStatus,GLenum);
    BA_PROC(GLboolean,IsFramebuffer,GLuint);
    BA_PROC(void,DeleteFramebuffers,GLsizei,const GLuint*);
    BA_PROC(void,ActiveTexture,GLenum);
    BA_PROC(void,BindSampler,GLuint,GLuint);
    BA_PROC(void,GetBooleani_v,GLenum,GLuint,GLboolean*);
    BA_PROC(void,ColorMaski,GLuint,GLboolean,GLboolean,GLboolean,GLboolean);
    BA_PROC(void,Enablei,GLenum,GLuint);
    BA_PROC(void,Disablei,GLenum,GLuint);
    BA_PROC(GLboolean,IsEnabledi,GLenum,GLuint);
    BA_PROC(void,BlendFuncSeparate,GLenum,GLenum,GLenum,GLenum);
    BA_PROC(void,BlendEquationSeparate,GLenum,GLenum);
#undef BA_PROC
    void (APIENTRY *blendIndexed)(GLuint,GLenum,GLenum,GLenum,GLenum){};
    void (APIENTRY *equationIndexed)(GLuint,GLenum,GLenum){};
    Api() {
        GLint major{};
        glGetIntegerv(0x821B /* GL_MAJOR_VERSION */,&major);
        if (major>=4) {
            blendIndexed=load<decltype(blendIndexed)>("glBlendFuncSeparatei");
            equationIndexed=load<decltype(equationIndexed)>("glBlendEquationSeparatei");
        }
    }
    void blend(GLenum s, GLenum d, GLenum sa, GLenum da) const {
        if (blendIndexed) blendIndexed(0,s,d,sa,da);
        else BlendFuncSeparate(s,d,sa,da);
    }
    void equation(GLenum rgb, GLenum alpha) const {
        if (equationIndexed) equationIndexed(0,rgb,alpha);
        else BlendEquationSeparate(rgb,alpha);
    }
};

// Isolated offscreen target for CPU readback. Never display or focus a window.
struct Offscreen {
    HWND window{};
    HDC dc{};
    HGLRC rc{};
    void create() {
        window = CreateWindowExW(0, L"STATIC", L"", WS_POPUP, 0,0,1,1,
                                 nullptr,nullptr,GetModuleHandleW(nullptr),nullptr);
        if (!window || !(dc = GetDC(window)))
            throw std::runtime_error("WGL hidden surface creation failed");
        PIXELFORMATDESCRIPTOR format{};
        format.nSize = sizeof(format);
        format.nVersion = 1;
        format.dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER;
        format.iPixelType = PFD_TYPE_RGBA;
        format.cColorBits = 32;
        format.cAlphaBits = 8;
        const int index = ChoosePixelFormat(dc,&format);
        if (!index || !SetPixelFormat(dc,index,&format) || !(rc = wglCreateContext(dc)))
            throw std::runtime_error("WGL context creation failed");
    }
    ~Offscreen() {
        if (rc) wglDeleteContext(rc);
        if (dc) ReleaseDC(window,dc);
        if (window) DestroyWindow(window);
    }
};

struct Current {
    HDC savedDc = wglGetCurrentDC();
    HGLRC savedRc = wglGetCurrentContext();
    bool switched{};
    explicit Current(const Offscreen& off, HGLRC owner) {
        if (!owner) throw std::runtime_error("Missing current WGL context");
        if (owner == savedRc) return;
        if (!off.rc || !wglMakeCurrent(off.dc,off.rc))
            throw std::runtime_error("Wrong WGL context or thread");
        switched = true;
    }
    ~Current() {
        if (switched) wglMakeCurrent(savedDc,savedRc);
    }
};

inline GLint query(GLenum token) {
    GLint n{};
    glGetIntegerv(token,&n);
    return n;
}

// Protect the application's GL state on both success and exceptions. Offscreen
// rendering can use its private context without saving unrelated host state.
struct State {
    const Api& gl;
    bool restore;
    GLint program{}, vao{}, array{}, drawFb{}, readFb{}, viewport[4]{};
    GLint srcRgb{},dstRgb{},srcAlpha{},dstAlpha{},eqRgb{},eqAlpha{};
    GLint unit{}, bound[2]{}, sampler[2]{}, pack{}, unpack{}, polygon[2]{};
    GLfloat clearColor[4]{};
    GLboolean mask[4]{},blend{};
    static constexpr GLenum caps[]{
        GL_SCISSOR_TEST,GL_DEPTH_TEST,GL_STENCIL_TEST,GL_CULL_FACE,
        GL_DITHER,GL_COLOR_LOGIC_OP,RasterizerDiscard,FramebufferSrgb,
        0x8F9D /* primitive restart */, 0x809E /* sample alpha to coverage */
    };
    static constexpr GLenum stores[]{
        GL_PACK_ALIGNMENT,GL_UNPACK_ALIGNMENT,GL_PACK_ROW_LENGTH,GL_UNPACK_ROW_LENGTH,
        GL_PACK_SKIP_PIXELS,GL_UNPACK_SKIP_PIXELS,GL_PACK_SKIP_ROWS,GL_UNPACK_SKIP_ROWS
    };
    GLboolean enabled[sizeof(caps)/sizeof(*caps)]{};
    GLint pixels[sizeof(stores)/sizeof(*stores)]{};

    explicit State(const Api& api, bool save) : gl(api), restore(save) {
        if (restore) {
            program=query(CurrentProgram); vao=query(VaoBinding); array=query(ArrayBinding);
            drawFb=query(DrawBinding); readFb=query(ReadBinding);
            srcRgb=query(SrcRgb); dstRgb=query(DstRgb);
            srcAlpha=query(SrcAlpha); dstAlpha=query(DstAlpha);
            eqRgb=query(EquationRgb); eqAlpha=query(EquationAlpha);
            pack=query(PackBinding); unpack=query(UnpackBinding);
            glGetIntegerv(GL_VIEWPORT,viewport);
            glGetFloatv(GL_COLOR_CLEAR_VALUE,clearColor);
            gl.GetBooleani_v(GL_COLOR_WRITEMASK,0,mask);
            blend=gl.IsEnabledi(GL_BLEND,0);
            glGetIntegerv(GL_POLYGON_MODE,polygon);
            unit=query(ActiveTex);
            for (int i=0;i<2;++i) {
                gl.ActiveTexture(Texture0+i);
                bound[i]=query(GL_TEXTURE_BINDING_2D);
                sampler[i]=query(SamplerBinding);
                gl.BindSampler(i,0);
            }
            for (size_t i=0;i<std::size(caps);++i) enabled[i]=glIsEnabled(caps[i]);
            for (size_t i=0;i<std::size(stores);++i) pixels[i]=query(stores[i]);
            gl.BindBuffer(PackBuffer,0);
            gl.BindBuffer(UnpackBuffer,0);
        }
        for (auto cap:caps) glDisable(cap);
        for (size_t i=0;i<std::size(stores);++i) glPixelStorei(stores[i],i<2?1:0);
        if (restore) gl.ColorMaski(0,GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);
        gl.Disablei(GL_BLEND,0);
        glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
        gl.ActiveTexture(Texture0);
        gl.equation(Add,Add);
    }

    ~State() {
        if (!restore) return;
        gl.UseProgram(program);
        gl.BindVertexArray(vao);
        gl.BindBuffer(ArrayBuffer,array);
        gl.BindBuffer(PackBuffer,pack);
        gl.BindBuffer(UnpackBuffer,unpack);
        gl.BindFramebuffer(DrawFramebuffer,drawFb);
        gl.BindFramebuffer(ReadFramebuffer,readFb);
        glViewport(viewport[0],viewport[1],viewport[2],viewport[3]);
        gl.equation(eqRgb,eqAlpha);
        gl.blend(srcRgb,dstRgb,srcAlpha,dstAlpha);
        if (blend) gl.Enablei(GL_BLEND,0); else gl.Disablei(GL_BLEND,0);
        glClearColor(clearColor[0],clearColor[1],clearColor[2],clearColor[3]);
        gl.ColorMaski(0,mask[0],mask[1],mask[2],mask[3]);
        if (polygon[0]==polygon[1]) glPolygonMode(GL_FRONT_AND_BACK,polygon[0]);
        else { glPolygonMode(GL_FRONT,polygon[0]); glPolygonMode(GL_BACK,polygon[1]); }
        for (int i=0;i<2;++i) {
            gl.ActiveTexture(Texture0+i);
            // Resizing can invalidate the previously borrowed output texture.
            glBindTexture(GL_TEXTURE_2D,glIsTexture(bound[i])?bound[i]:0);
            gl.BindSampler(i,sampler[i]);
        }
        gl.ActiveTexture(unit);
        for (size_t i=0;i<std::size(stores);++i) glPixelStorei(stores[i],pixels[i]);
        for (size_t i=0;i<std::size(caps);++i)
            if (enabled[i]) glEnable(caps[i]); else glDisable(caps[i]);
    }
};
}
