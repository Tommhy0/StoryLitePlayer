// Live WGL test: attached and isolated renderers, nonuniform opaque backdrop,
// top-left readback, Screen compositing, resize and common host state.
#include "../src/gl_windows.hpp"
#include "ClickFX.hpp"
#include <algorithm>
#include <cstdio>

namespace {
using namespace ba::glwin;
void require(bool good, const char* message) {
    if (!good) throw std::runtime_error(message);
}

void checkState(const Api& gl, HGLRC owner, GLuint fbo, GLuint texture) {
    GLboolean mask[4]{};
    gl.GetBooleani_v(GL_COLOR_WRITEMASK,0,mask);
    require(owner==wglGetCurrentContext(),"Wrong WGL context");
    require(query(GL_TEXTURE_BINDING_2D)==GLint(texture),"Texture binding");
    require(query(DrawBinding)==GLint(fbo) && query(ReadBinding)==GLint(fbo),"Framebuffer");
    require(query(GL_PACK_ROW_LENGTH)==777 && query(GL_UNPACK_ROW_LENGTH)==777,"Row length");
    require(glIsEnabled(GL_SCISSOR_TEST) && glIsEnabled(FramebufferSrgb),"Scissor / sRGB");
    require(mask[0] && !mask[1] && mask[2] && !mask[3],"Write mask");
    require(gl.IsEnabledi(GL_BLEND,0) && query(SrcRgb)==GL_SRC_ALPHA,"Blend state");
    require(!glGetError(),"Unexpected GL error");
}
}

int main() try {
    using namespace ba::glwin;
    Offscreen host;
    host.create();
    Current current(host,host.rc);
    Api gl;
    ba::Frame frame;
    constexpr int w=253,h=149;
    frame.width=w;
    frame.height=h;
    frame.emission={
        4,5,   .03f,.2f, .1f,.7f,
        242,5, .15f,.01f,.4f,.6f,
        4,137, .02f,.2f, .2f,.8f
    };
    std::vector<uint8_t> bg(w*h*4),overlay(bg.size()),result(bg.size());
    for (int y=0;y<h;++y) for (int x=0;x<w;++x) {
        auto* p=&bg[(y*w+x)*4];
        p[0]=uint8_t(x); p[1]=uint8_t(y); p[2]=uint8_t(x^y); p[3]=255;
    }
    GLuint texture{},fbo{};
    glGenTextures(1,&texture);
    glBindTexture(GL_TEXTURE_2D,texture);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
    glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,w,h,0,GL_RGBA,GL_UNSIGNED_BYTE,bg.data());
    gl.GenFramebuffers(1,&fbo);
    gl.BindFramebuffer(Framebuffer,fbo);
    gl.FramebufferTexture2D(Framebuffer,Attachment0,GL_TEXTURE_2D,texture,0);
    glEnable(GL_SCISSOR_TEST);
    glScissor(0,0,1,1);
    glEnable(FramebufferSrgb);
    gl.ColorMaski(0,1,0,1,0);
    gl.Enablei(GL_BLEND,0);
    gl.blend(GL_SRC_ALPHA,GL_ONE,GL_ONE,GL_ONE);
    glPixelStorei(GL_PACK_ROW_LENGTH,777);
    glPixelStorei(GL_UNPACK_ROW_LENGTH,777);
    {
        auto privateGL=ba::makeGL();
        privateGL->render(frame,overlay);
    }
    checkState(gl,host.rc,fbo,texture);
    require(overlay[(10*w+10)*4]>0 && overlay[((h-11)*w+10)*4]==0,"Vertical orientation");
    auto renderer=ba::makeGL(true);
    renderer->render(frame,result);
    require(overlay==result && glIsTexture(GLuint(renderer->texture())),"Attached output");
    renderer->render(frame,{});
    renderer->composite(fbo);
    checkState(gl,host.rc,fbo,texture);
    glPixelStorei(GL_PACK_ROW_LENGTH,0);
    glReadPixels(0,0,w,h,GL_RGBA,GL_UNSIGNED_BYTE,result.data());
    int worst=0;
    for (int y=0;y<h;++y) for (int i=0;i<w*4;++i) {
        int src=overlay[(h-y-1)*w*4+i];
        int k=y*w*4+i;
        int expected=src+(bg[k]*(255-src)+127)/255;
        if (i%4==3) require(result[k]==255,"Destination alpha");
        worst=std::max(worst,std::abs(expected-int(result[k])));
    }
    require(worst<=1,"Screen blend");
    glPixelStorei(GL_PACK_ROW_LENGTH,777);
    frame.dpr=1.5;
    renderer->render(frame,{});
    frame.width=frame.height=1;
    renderer->render(frame,{});
    frame.indices={1,2,3}; frame.ring.resize(9);
    try {
        renderer->render(frame,{});
        throw std::runtime_error("Out-of-bounds ring index accepted");
    } catch (const std::invalid_argument&) {}
    std::printf("%s, Screen max error %d\n",renderer->name().c_str(),worst);
    renderer.reset();
    checkState(gl,host.rc,fbo,texture);
    gl.DeleteFramebuffers(1,&fbo);
    glDeleteTextures(1,&texture);
} catch (const std::exception& error) {
    std::fprintf(stderr,"GL test failed: %s\n",error.what());
    return 1;
}
