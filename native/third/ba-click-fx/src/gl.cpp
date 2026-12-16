// OpenGL 3.3 / OpenGL ES 3 implementation of ba-click-fx 1.3.9 webgl2-effect.js.
// Copyright (c) 2026 CialloKing. MIT license. See LICENSE.
#ifdef __ANDROID__
#include "gl_android.hpp"
#else
#include "gl_windows.hpp"
#endif
#include "glsl.hpp"
#include "internal.hpp"
#include <algorithm>
#include <cmath>
#include <limits>
#include <numbers>
#include <optional>

namespace ba {
namespace {
#ifdef __ANDROID__
using namespace gles;
using Context = EGLContext;
constexpr auto currentContext = &eglGetCurrentContext;
#else
using namespace glwin;
using Context = HGLRC;
constexpr auto currentContext = &wglGetCurrentContext;
#endif

enum Pass { Disk, Particle, Scene, Ring, Prefilter, Down, Up, Final, Screen, PassCount };
enum Mesh { Circle, Trail, Emission, RingMesh, Triangle, Fullscreen, MeshCount };
struct Target {
    int width{}, height{};
    GLuint texture{}, fbo{};
};
struct Level { Target down, up; };

double toLinear(double value) {
    if (value <= 0.04045) return std::max(0.,value) / 12.92;
    if (value < 1.) return std::pow((value+0.055)/1.055,2.4);
    return std::pow(value,2.2);
}

class GLRenderer final : public Renderer {
    Offscreen off;
    Context owner{};
    std::optional<Api> gl;
    std::string label;
    GLuint programs[PassCount]{}, vao[MeshCount]{}, buffers[MeshCount]{};
    GLuint textures[MeshCount]{};
    int maxTexture{}, maxViewport[2]{};
    GLuint active{};
    Target scene, output;
    std::vector<Level> pyramid;
    float sampleScale{};
    GLenum hdrFormat=Rgba16f;
    double storageScale=1.;

    void compile(GLuint program, GLenum kind, const char* source) {
        const auto shader = gl->CreateShader(kind);
        if (!shader) throw std::runtime_error("OpenGL shader creation failed");
        const char* parts[]={glsl::profile,source};
        gl->ShaderSource(shader,2,parts,nullptr);
        gl->CompileShader(shader);
        GLint success{};
        gl->GetShaderiv(shader,CompileStatus,&success);
        if (!success) {
            char log[4096]{};
            gl->GetShaderInfoLog(shader,sizeof log,nullptr,log);
            gl->DeleteShader(shader);
            throw std::runtime_error(std::string("OpenGL shader compilation failed: ")+log);
        }
        gl->AttachShader(program,shader);
        gl->DeleteShader(shader);
    }

    void build(Pass id, const char* vertex, const char* fragment) {
        const auto p = programs[id] = gl->CreateProgram();
        if (!p) throw std::runtime_error("OpenGL program creation failed");
        compile(p,VertexShader,vertex);
        compile(p,FragmentShader,fragment);
        gl->LinkProgram(p);
        GLint success{};
        gl->GetProgramiv(p,LinkStatus,&success);
        if (!success) {
            char log[4096]{};
            gl->GetProgramInfoLog(p,sizeof log,nullptr,log);
            throw std::runtime_error(std::string("OpenGL link failed: ")+log);
        }
    }

    void textureData(GLuint& slot, GLenum format, int w, int h,
                     const uint8_t* pixels=nullptr, GLenum wrap=ClampToEdge) {
        glGenTextures(1,&slot);
        glBindTexture(GL_TEXTURE_2D,slot);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,wrap);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,wrap);
        glTexImage2D(GL_TEXTURE_2D,0,format,w,h,0,format==R8?GL_RED:GL_RGBA,
                     format==Rgba16f?GL_FLOAT:GL_UNSIGNED_BYTE,pixels);
    }

    void uploadImage(Mesh mesh, const Image& image, GLenum wrap) {
        textureData(textures[mesh],mesh==RingMesh?R8:Srgb8Alpha8,
                    image.width,image.height,image.data,wrap);
    }

    void layout(Mesh mesh, std::initializer_list<int> components) {
        gl->BindVertexArray(vao[mesh]);
        gl->BindBuffer(ArrayBuffer,buffers[mesh]);
        int stride=0,offset=0;
        for (auto n:components) stride+=n;
        GLuint location=0;
        for (auto n:components) {
            gl->VertexAttribPointer(location,n,GL_FLOAT,GL_FALSE,stride*sizeof(float),
                                    reinterpret_cast<void*>(offset*sizeof(float)));
            gl->EnableVertexAttribArray(location++);
            offset+=n;
        }
    }

    void makeTarget(Target& t, int w, int h, GLenum format) {
        t.width=w; t.height=h;
        textureData(t.texture,format,w,h);
        gl->GenFramebuffers(1,&t.fbo);
        gl->BindFramebuffer(Framebuffer,t.fbo);
        gl->FramebufferTexture2D(Framebuffer,Attachment0,GL_TEXTURE_2D,t.texture,0);
        if (gl->CheckFramebufferStatus(Framebuffer)!=FramebufferComplete)
            throw std::runtime_error("OpenGL framebuffer incomplete");
    }
    void release(Target& t) {
        gl->DeleteFramebuffers(1,&t.fbo);
        glDeleteTextures(1,&t.texture);
        t={};
    }
    void releaseTargets() {
        for (auto& level:pyramid) { release(level.up); release(level.down); }
        pyramid.clear();
        release(scene);
        release(output);
    }

    void resize(const Frame& frame, int w, int h) {
        const double scale=std::clamp(frame.resolutionScale,.1,.75);
        int pw=std::max(1,int(w*scale)),ph=std::max(1,int(h*scale));
        const double iterations=std::log2(std::max(pw,ph))+
                                std::clamp(frame.diffusion,0.,10.)-10.;
        const auto levels=std::clamp(int(std::floor(iterations)),1,16);
        sampleScale=float(.5+iterations-std::floor(iterations));
        if (scene.width==w && scene.height==h && int(pyramid.size())==levels &&
            pyramid.front().down.width==pw && pyramid.front().down.height==ph) return;

        releaseTargets();
        try {
            makeTarget(scene,w,h,hdrFormat);
            makeTarget(output,w,h,GL_RGBA8);
            pyramid.resize(levels);
            for (int i=0;i<levels;++i) {
                makeTarget(pyramid[i].down,pw,ph,hdrFormat);
                if (i+1<levels) makeTarget(pyramid[i].up,pw,ph,hdrFormat);
                pw=std::max(1,pw/2); ph=std::max(1,ph/2);
            }
        } catch (...) {
            releaseTargets();
            throw;
        }
    }

    void begin(Pass pass) {
        active=programs[pass];
        gl->UseProgram(active);
    }
    GLint uniform(const char* key) const { return gl->GetUniformLocation(active,key); }
    void flag(const char* key, bool value) { gl->Uniform1i(uniform(key),value); }
    void scalar(const char* key, double value) { gl->Uniform1f(uniform(key),float(value)); }
    void texel(const char* key, const Target& t) {
        gl->Uniform2f(uniform(key),float(1./t.width),float(1./t.height));
    }
    void sample(const char* key, GLuint texture, int unit=0) {
        gl->ActiveTexture(Texture0+unit);
        glBindTexture(GL_TEXTURE_2D,texture);
        gl->Uniform1i(uniform(key),unit);
    }
    void bind(const Target& target) {
        gl->BindFramebuffer(Framebuffer,target.fbo);
        glViewport(0,0,target.width,target.height);
    }
    void fullscreen(const Target& target) {
        bind(target);
        gl->BindVertexArray(vao[Fullscreen]);
        glDrawArrays(GL_TRIANGLES,0,3);
    }

    void draw(const Frame& frame, Mesh mesh, Pass pass,
              const std::vector<float>& vertices, int stride) {
        if (vertices.empty()) return;
        const auto count=vertices.size()/stride;
        if (count*stride!=vertices.size() || count>std::numeric_limits<GLsizei>::max())
            throw std::invalid_argument("Invalid ClickFX vertex buffer");
        begin(pass);
        gl->Uniform2f(uniform("u_displaySize"),float(frame.width),float(frame.height));
        flag("u_transparentOverlay",true);
        scalar("u_emissionScale",storageScale);
        if (mesh!=Emission) sample("u_texture",textures[mesh]);
        if (pass==Particle) {
            flag("u_alphaModulatesEmission",mesh==Triangle);
            flag("u_antialiasGeometryCoverage",mesh==Trail);
            flag("u_roundTriangle",mesh==Triangle);
        }
        gl->BindVertexArray(vao[mesh]);
        gl->BindBuffer(ArrayBuffer,buffers[mesh]);
        gl->BufferData(ArrayBuffer,vertices.size()*sizeof(float),vertices.data(),DynamicDraw);
        if (mesh==RingMesh) {
            auto& idx=frame.indices;
            if (idx.size()>std::numeric_limits<GLsizei>::max() ||
                std::any_of(idx.begin(),idx.end(),[count](uint32_t n){return n>=count;}))
                throw std::invalid_argument("Invalid ClickFX ring indices");
            gl->BindBuffer(ElementBuffer,buffers[Fullscreen]); // fullscreen uses gl_VertexID
            gl->BufferData(ElementBuffer,idx.size()*sizeof(uint32_t),idx.data(),DynamicDraw);
            glDrawElements(GL_TRIANGLES,GLsizei(idx.size()),GL_UNSIGNED_INT,nullptr);
        } else {
            glDrawArrays(GL_TRIANGLES,0,GLsizei(count));
        }
    }

    void geometry(const Frame& frame) {
        bind(scene);
        glClearColor(0,0,0,0);
        glClear(GL_COLOR_BUFFER_BIT);
        gl->Enablei(GL_BLEND,0);
        gl->blend(GL_ONE,GL_ONE_MINUS_SRC_ALPHA,GL_ONE,GL_ONE_MINUS_SRC_ALPHA);
        draw(frame,Circle,Disk,frame.disk,8);
        // Add emission, but keep the union of particle coverage in alpha.
        gl->blend(GL_ONE,GL_ONE,GL_ONE,GL_ONE_MINUS_SRC_ALPHA);
        draw(frame,Trail,Particle,frame.trail,9);
        draw(frame,Emission,Scene,frame.emission,6);
        draw(frame,RingMesh,Ring,frame.ring,9);
        draw(frame,Triangle,Particle,frame.triangle,9);
        gl->Disablei(GL_BLEND,0);
    }

#ifdef __ANDROID__
    bool canBlendHalfFloat() {
        // ES 3.2 and both color-buffer extensions allow blending on 16F.
        // Verify the actual attachment and draw before allocating the pyramid.
        if (!gl->halfFloatColor) return false;
        Frame probe;
        probe.width=probe.height=1;
        probe.emission={0,0,2,2,2,1, 2,0,2,2,2,1, 0,2,2,2,2,1};
        bool ok=false;
        try {
            makeTarget(scene,1,1,Rgba16f);
            geometry(probe);
            ok=true;
        } catch (const std::runtime_error&) {
            // Some drivers advertise the format but reject it as an attachment.
        }
        release(scene);
        return glGetError()==GL_NO_ERROR && ok;
    }
#endif

    void bloom(const Frame& frame) {
        begin(Prefilter);
        sample("u_source",scene.texture);
        texel("u_sourceTexel",scene);
        scalar("u_threshold",toLinear(frame.threshold)*storageScale);
        scalar("u_softKnee",std::clamp(frame.softKnee,0.,1.));
        scalar("u_clampMax",65504.);
        fullscreen(pyramid.front().down);
        for (size_t i=1;i<pyramid.size();++i) {
            const auto& prev=pyramid[i-1].down;
            begin(Down);
            sample("u_source",prev.texture);
            texel("u_sourceTexel",prev);
            fullscreen(pyramid[i].down);
        }
        auto* accumulated=&pyramid.back().down;
        for (size_t i=pyramid.size()-1;i>0;--i) {
            auto& fine=pyramid[i-1];
            begin(Up);
            sample("u_accumulatedCoarse",accumulated->texture);
            sample("u_currentFine",fine.down.texture,1);
            texel("u_accumulatedCoarseTexel",*accumulated);
            scalar("u_sampleScale",sampleScale);
            fullscreen(fine.up);
            accumulated=&fine.up;
        }
        begin(Final);
        sample("u_bloom",accumulated->texture);
        sample("u_scene",scene.texture,1);
        sample("u_sceneEnergy",scene.texture,1);
        texel("u_bloomTexel",*accumulated);
        scalar("u_sampleScale",sampleScale);
        scalar("u_sceneScale",1./storageScale);
        scalar("u_intensity",std::expm1(std::max(0.,frame.intensity)/10.*std::numbers::ln2)/storageScale);
        flag("u_hasScene",true);
        flag("u_transparentOverlay",true);
        flag("u_hostAdditive",true);
        fullscreen(output);
    }

public:
    void init(bool attach) {
        if (!attach) off.create();
        owner=attach?currentContext():off.rc;
        Current current(off,owner);
        gl.emplace();
        State state(*gl,attach);
        label=std::string("OpenGL ")+reinterpret_cast<const char*>(glGetString(GL_VERSION))+
              " / "+reinterpret_cast<const char*>(glGetString(GL_RENDERER));
        maxTexture=query(GL_MAX_TEXTURE_SIZE);
        glGetIntegerv(GL_MAX_VIEWPORT_DIMS,maxViewport);
        using namespace glsl;
        build(Disk,SCENE_DISK_VERTEX_SHADER,SCENE_DISK_FRAGMENT_SHADER);
        build(Particle,TRIANGLE_VERTEX_SHADER,TRIANGLE_FRAGMENT_SHADER);
        build(Scene,EMISSION_VERTEX_SHADER,SCENE_FRAGMENT_SHADER);
        build(Ring,DISSOLVE_RING_VERTEX_SHADER,DISSOLVE_RING_FRAGMENT_SHADER);
        build(Prefilter,FULLSCREEN_VERTEX_SHADER,PREFILTER_FRAGMENT_SHADER);
        build(Down,FULLSCREEN_VERTEX_SHADER,DOWNSAMPLE_FRAGMENT_SHADER);
        build(Up,FULLSCREEN_VERTEX_SHADER,UPSAMPLE_FRAGMENT_SHADER);
        build(Final,FULLSCREEN_VERTEX_SHADER,FINAL_FRAGMENT_SHADER);
        build(Screen,FULLSCREEN_VERTEX_SHADER,R"glsl(
            uniform sampler2D u_overlay;
            layout(location=0) out vec4 outColor;
            void main() { outColor = texelFetch(u_overlay,ivec2(gl_FragCoord.xy),0); }
        )glsl");
        gl->GenVertexArrays(MeshCount,vao);
        gl->GenBuffers(MeshCount,buffers);
        layout(Circle,{2,2,3,1});
        layout(Emission,{2,3,1});
        for (auto mesh:{Trail,RingMesh,Triangle}) layout(mesh,{2,2,3,1,1});
        uploadImage(Circle,circleTex,GL_REPEAT);
        uploadImage(Trail,trailTex,GL_REPEAT);
        uploadImage(Triangle,overlayTex,ClampToEdge);
        uploadImage(RingMesh,ringTex,ClampToEdge);
        if (auto err=glGetError()) throw std::runtime_error("OpenGL init error "+std::to_string(err));
#ifdef __ANDROID__
        if (!canBlendHalfFloat()) {
            // sRGB8 is color-renderable in ES 3.0. Scale linear RGB before
            // blending to retain highlights over the bloom threshold, while
            // sRGB encoding preserves dim edges. Scene coverage stays unscaled.
            hdrFormat=Srgb8Alpha8;
            storageScale=1./16.;
            label+=" / scaled sRGB8";
        } else label+=" / RGBA16F";
#endif
    }

    ~GLRenderer() override {
        if (!gl) return;
        try {
            Current current(off,owner);
            releaseTargets();
            glDeleteTextures(MeshCount,textures);
            gl->DeleteVertexArrays(MeshCount,vao);
            gl->DeleteBuffers(MeshCount,buffers);
            for (auto p:programs) if (p) gl->DeleteProgram(p);
        } catch (...) {
            // Host context already lost. Never delete objects in an unrelated context.
        }
    }
    std::string name() const override { return label; }
    uintptr_t texture() const override { return output.texture; }

    void composite(uintptr_t target) override {
        if (off.rc) throw std::logic_error("GL composite requires makeGL(true)");
        if (!output.texture) throw std::logic_error("Render before GL composite");
        Current current(off,owner);
        State state(*gl,true);
        if (target>std::numeric_limits<GLuint>::max() ||
            (target && (!gl->IsFramebuffer(GLuint(target)) || target==output.fbo)))
            throw std::invalid_argument("Invalid GL composite framebuffer");
        gl->BindFramebuffer(DrawFramebuffer,GLuint(target));
        if (gl->CheckFramebufferStatus(DrawFramebuffer)!=FramebufferComplete)
            throw std::invalid_argument("Incomplete GL composite framebuffer");
#ifdef __ANDROID__
        if (gl->srgbControl) glDisable(FramebufferSrgb);
#endif
        glViewport(0,0,output.width,output.height);
        // CSS screen on an opaque backdrop with premultiplied input simplifies
        // to src.rgb + dst.rgb * (1-src.rgb). Preserve the target's alpha.
        gl->Enablei(GL_BLEND,0);
        gl->blend(GL_ONE,GL_ONE_MINUS_SRC_COLOR,GL_ZERO,GL_ONE);
        begin(Screen);
        sample("u_overlay",output.texture);
        gl->BindVertexArray(vao[Fullscreen]);
        glDrawArrays(GL_TRIANGLES,0,3);
        if (auto err=glGetError()) throw std::runtime_error("OpenGL composite error "+std::to_string(err));
    }

    void render(const Frame& frame, std::span<uint8_t> pixels) override {
        const double dpr=std::clamp(frame.dpr,1.,4.);
        const double width=std::round(frame.width*dpr),height=std::round(frame.height*dpr);
        if (!(width>=1 && width<=std::min(maxTexture,maxViewport[0]) &&
              height>=1 && height<=std::min(maxTexture,maxViewport[1])) ||
            !std::isfinite(frame.resolutionScale) || !std::isfinite(frame.diffusion))
            throw std::invalid_argument("Invalid OpenGL frame dimensions");
        const int w=int(width),h=int(height);
        const size_t stride=4ull*w;
        if (!pixels.empty() && pixels.size()<stride*h)
            throw std::invalid_argument("OpenGL RGBA readback buffer too small");
        Current current(off,owner);
        State state(*gl,!off.rc);
        resize(frame,w,h);
        geometry(frame);
        bloom(frame);
        if (!pixels.empty()) {
            glReadPixels(0,0,w,h,GL_RGBA,GL_UNSIGNED_BYTE,pixels.data());
            // Match WebGL capture and D3D staging orientation on CPU.
            for (int y=0;y<h/2;++y) {
                auto first=pixels.data()+stride*y;
                std::swap_ranges(first,first+stride,pixels.data()+stride*(h-1-y));
            }
        }
        if (auto err=glGetError()) throw std::runtime_error("OpenGL frame error "+std::to_string(err));
    }
};
}

std::unique_ptr<Renderer> makeGL(bool useCurrentContext) {
    auto result=std::make_unique<GLRenderer>();
    result->init(useCurrentContext);
    return result;
}
}
