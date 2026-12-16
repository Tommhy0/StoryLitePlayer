#pragma once
#include <cstdint>
#include <memory>
#include <span>
#include <vector>
#include <string>
namespace ba {
struct Frame {
    int width=640, height=360; // logical px
    double dpr=1, intensity=1.7, diffusion=7, resolutionScale=.5, threshold=1, softKnee=0;
    std::vector<float> disk, ring, triangle, trail, emission;
    std::vector<uint32_t> indices;
};
struct Renderer {
    virtual ~Renderer()=default;
    virtual std::string name() const=0;
    // RGBA8, top-left first. Empty span skips readback.
    virtual void render(const Frame&, std::span<uint8_t> rgba)=0;
    virtual void composite(uintptr_t target)=0; // matching opaque RTV* or FBO, screen in sRGB bytes
    virtual uintptr_t texture() const=0; // borrowed GL texture name or ID3D11ShaderResourceView*
};
std::unique_ptr<Renderer> makeGL(bool useCurrentContext=false);
std::unique_ptr<Renderer> makeD3D(bool warp=false, void* device=nullptr);
}

