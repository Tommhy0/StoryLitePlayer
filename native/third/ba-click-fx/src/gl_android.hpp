// Android adapter for the shared ClickFX renderer. The application owns EGL.
#pragma once
#include <EGL/egl.h>
#include <GLES3/gl3.h>
#include <iterator>
#include <stdexcept>
#include <string>
#include <string_view>

namespace ba::gles {
inline constexpr GLenum
    Texture0=GL_TEXTURE0, ArrayBuffer=GL_ARRAY_BUFFER, ElementBuffer=GL_ELEMENT_ARRAY_BUFFER,
    DynamicDraw=GL_DYNAMIC_DRAW, VertexShader=GL_VERTEX_SHADER, FragmentShader=GL_FRAGMENT_SHADER,
    CompileStatus=GL_COMPILE_STATUS, LinkStatus=GL_LINK_STATUS,
    Framebuffer=GL_FRAMEBUFFER, DrawFramebuffer=GL_DRAW_FRAMEBUFFER,
    FramebufferComplete=GL_FRAMEBUFFER_COMPLETE, Attachment0=GL_COLOR_ATTACHMENT0,
    ClampToEdge=GL_CLAMP_TO_EDGE, Srgb8Alpha8=GL_SRGB8_ALPHA8, R8=GL_R8, Rgba16f=GL_RGBA16F,
    FramebufferSrgb=0x8DB9; // GL_EXT_sRGB_write_control

struct Offscreen {
    EGLContext rc=EGL_NO_CONTEXT;
    void create() {
        throw std::logic_error("Android ClickFX requires makeGL(true) with a current EGL context");
    }
};

struct Current {
    explicit Current(const Offscreen&, EGLContext owner) {
        if (!owner || owner!=eglGetCurrentContext())
            throw std::runtime_error("Missing or wrong ClickFX EGL context");
    }
};

inline GLint query(GLenum token) {
    GLint n{};
    glGetIntegerv(token,&n);
    return n;
}

struct Api {
    // Android exposes the ES 3.0 core directly through libGLESv3.
#define BA_ES(name) static constexpr auto name = &gl##name
    BA_ES(CreateShader); BA_ES(ShaderSource); BA_ES(CompileShader);
    BA_ES(GetShaderiv); BA_ES(GetShaderInfoLog); BA_ES(DeleteShader);
    BA_ES(CreateProgram); BA_ES(AttachShader); BA_ES(LinkProgram);
    BA_ES(GetProgramiv); BA_ES(GetProgramInfoLog); BA_ES(UseProgram); BA_ES(DeleteProgram);
    BA_ES(GetUniformLocation); BA_ES(Uniform1i); BA_ES(Uniform1f); BA_ES(Uniform2f);
    BA_ES(GenVertexArrays); BA_ES(BindVertexArray); BA_ES(DeleteVertexArrays);
    BA_ES(GenBuffers); BA_ES(BindBuffer); BA_ES(BufferData); BA_ES(DeleteBuffers);
    BA_ES(VertexAttribPointer); BA_ES(EnableVertexAttribArray);
    BA_ES(GenFramebuffers); BA_ES(BindFramebuffer); BA_ES(FramebufferTexture2D);
    BA_ES(CheckFramebufferStatus); BA_ES(IsFramebuffer); BA_ES(DeleteFramebuffers);
    BA_ES(ActiveTexture);
#undef BA_ES

    bool halfFloatColor{}, srgbControl{};

    // ES 3.2 and EXT/OES_draw_buffers_indexed can have different blending and
    // write masks on different attachments. Only ever modify attachment 0.
    void (GL_APIENTRY *enableAt)(GLenum,GLuint){};
    void (GL_APIENTRY *disableAt)(GLenum,GLuint){};
    void (GL_APIENTRY *blendAt)(GLuint,GLenum,GLenum,GLenum,GLenum){};
    void (GL_APIENTRY *equationAt)(GLuint,GLenum,GLenum){};
    void (GL_APIENTRY *maskAt)(GLuint,GLboolean,GLboolean,GLboolean,GLboolean){};

    Api() {
        const auto* version=reinterpret_cast<const char*>(glGetString(GL_VERSION));
        if (!version || !std::string_view(version).starts_with("OpenGL ES 3."))
            throw std::runtime_error("ClickFX requires OpenGL ES 3.0 or newer");
        const bool es32=query(GL_MINOR_VERSION)>=2;
        halfFloatColor=es32;
        bool extIndexed=false, oesIndexed=false;
        for (GLint i=0,n=query(GL_NUM_EXTENSIONS);i<n;++i) {
            std::string_view ext(reinterpret_cast<const char*>(glGetStringi(GL_EXTENSIONS,i)));
            if (ext=="GL_EXT_color_buffer_half_float" || ext=="GL_EXT_color_buffer_float")
                halfFloatColor=true;
            if (ext=="GL_EXT_sRGB_write_control") srgbControl=true;
            if (ext=="GL_EXT_draw_buffers_indexed") extIndexed=true;
            if (ext=="GL_OES_draw_buffers_indexed") oesIndexed=true;
        }
        if (!es32 && !extIndexed && !oesIndexed) return;
        const char* suffix=es32?"":extIndexed?"EXT":"OES";
#define BA_INDEXED(member,symbol) member=reinterpret_cast<decltype(member)>( \
            eglGetProcAddress((std::string(symbol)+suffix).c_str()))
        BA_INDEXED(enableAt,"glEnablei");
        BA_INDEXED(disableAt,"glDisablei");
        BA_INDEXED(blendAt,"glBlendFuncSeparatei");
        BA_INDEXED(equationAt,"glBlendEquationSeparatei");
        BA_INDEXED(maskAt,"glColorMaski");
#undef BA_INDEXED
        if (!enableAt || !disableAt) enableAt=disableAt=nullptr;
    }
    void Enablei(GLenum cap, GLuint i) const {
        if (enableAt) enableAt(cap,i); else glEnable(cap);
    }
    void Disablei(GLenum cap, GLuint i) const {
        if (disableAt) disableAt(cap,i); else glDisable(cap);
    }
    void blend(GLenum s, GLenum d, GLenum sa, GLenum da) const {
        if (blendAt) blendAt(0,s,d,sa,da); else glBlendFuncSeparate(s,d,sa,da);
    }
    void equation(GLenum rgb, GLenum alpha) const {
        if (equationAt) equationAt(0,rgb,alpha); else glBlendEquationSeparate(rgb,alpha);
    }
    void colorMask(GLboolean r, GLboolean g, GLboolean b, GLboolean a) const {
        if (maskAt) maskAt(0,r,g,b,a); else glColorMask(r,g,b,a);
    }
};

// Save both framebuffer bindings, pixel transfers (including PBOs) and all
// texture units used by ClickFX. The element-buffer binding belongs to the VAO.
struct State {
    const Api& gl;
    GLint program=query(GL_CURRENT_PROGRAM), vao=query(GL_VERTEX_ARRAY_BINDING);
    GLint array=query(GL_ARRAY_BUFFER_BINDING), pack=query(GL_PIXEL_PACK_BUFFER_BINDING);
    GLint unpack=query(GL_PIXEL_UNPACK_BUFFER_BINDING);
    GLint drawFb=query(GL_DRAW_FRAMEBUFFER_BINDING), readFb=query(GL_READ_FRAMEBUFFER_BINDING);
    GLint srcRgb=query(GL_BLEND_SRC_RGB),dstRgb=query(GL_BLEND_DST_RGB);
    GLint srcAlpha=query(GL_BLEND_SRC_ALPHA),dstAlpha=query(GL_BLEND_DST_ALPHA);
    GLint eqRgb=query(GL_BLEND_EQUATION_RGB),eqAlpha=query(GL_BLEND_EQUATION_ALPHA);
    GLint unit=query(GL_ACTIVE_TEXTURE), bound[2]{}, sampler[2]{}, viewport[4]{};
    GLfloat clearColor[4]{};
    GLboolean mask[4]{}, blend=glIsEnabled(GL_BLEND), srgb{};
    static constexpr GLenum caps[]{
        GL_SCISSOR_TEST,GL_DEPTH_TEST,GL_STENCIL_TEST,GL_CULL_FACE,GL_DITHER,
        GL_RASTERIZER_DISCARD,GL_SAMPLE_ALPHA_TO_COVERAGE,GL_SAMPLE_COVERAGE
    };
    static constexpr GLenum stores[]{
        GL_PACK_ALIGNMENT,GL_UNPACK_ALIGNMENT,GL_PACK_ROW_LENGTH,GL_UNPACK_ROW_LENGTH,
        GL_PACK_SKIP_PIXELS,GL_UNPACK_SKIP_PIXELS,GL_PACK_SKIP_ROWS,GL_UNPACK_SKIP_ROWS
    };
    GLboolean enabled[std::size(caps)]{};
    GLint pixels[std::size(stores)]{};

    explicit State(const Api& api, bool) : gl(api) {
        glGetIntegerv(GL_VIEWPORT,viewport);
        glGetFloatv(GL_COLOR_CLEAR_VALUE,clearColor);
        glGetBooleanv(GL_COLOR_WRITEMASK,mask);
        for (int i=0;i<2;++i) {
            glActiveTexture(GL_TEXTURE0+i);
            bound[i]=query(GL_TEXTURE_BINDING_2D);
            sampler[i]=query(GL_SAMPLER_BINDING);
            glBindSampler(i,0);
        }
        glActiveTexture(GL_TEXTURE0);
        for (size_t i=0;i<std::size(caps);++i) {
            enabled[i]=glIsEnabled(caps[i]);
            if (enabled[i]) glDisable(caps[i]);
        }
        for (size_t i=0;i<std::size(stores);++i) {
            pixels[i]=query(stores[i]);
            glPixelStorei(stores[i],i<2?1:0);
        }
        glBindBuffer(GL_PIXEL_PACK_BUFFER,0);
        glBindBuffer(GL_PIXEL_UNPACK_BUFFER,0);
        gl.colorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);
        gl.Disablei(GL_BLEND,0);
        gl.equation(GL_FUNC_ADD,GL_FUNC_ADD);
        if (gl.srgbControl) {
            srgb=glIsEnabled(FramebufferSrgb);
            glEnable(FramebufferSrgb);
        }
    }
    ~State() {
        glUseProgram(program);
        glBindVertexArray(vao);
        glBindBuffer(GL_ARRAY_BUFFER,array);
        glBindBuffer(GL_PIXEL_PACK_BUFFER,pack);
        glBindBuffer(GL_PIXEL_UNPACK_BUFFER,unpack);
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER,drawFb);
        glBindFramebuffer(GL_READ_FRAMEBUFFER,readFb);
        glViewport(viewport[0],viewport[1],viewport[2],viewport[3]);
        gl.equation(eqRgb,eqAlpha);
        gl.blend(srcRgb,dstRgb,srcAlpha,dstAlpha);
        if (blend) gl.Enablei(GL_BLEND,0); else gl.Disablei(GL_BLEND,0);
        glClearColor(clearColor[0],clearColor[1],clearColor[2],clearColor[3]);
        gl.colorMask(mask[0],mask[1],mask[2],mask[3]);
        if (gl.srgbControl) { if (srgb) glEnable(FramebufferSrgb); else glDisable(FramebufferSrgb); }
        for (int i=0;i<2;++i) {
            glActiveTexture(GL_TEXTURE0+i);
            glBindTexture(GL_TEXTURE_2D,glIsTexture(bound[i])?bound[i]:0);
            glBindSampler(i,sampler[i]);
        }
        glActiveTexture(unit);
        for (size_t i=0;i<std::size(stores);++i) glPixelStorei(stores[i],pixels[i]);
        for (size_t i=0;i<std::size(caps);++i) if (enabled[i]) glEnable(caps[i]);
    }
};
}
