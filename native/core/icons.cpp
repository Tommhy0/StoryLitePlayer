#include "draw.h"
#include <algorithm>
#define NANOSVG_IMPLEMENTATION
#include <nanosvg/nanosvg.h>
#define NANOSVGRAST_IMPLEMENTATION
#include <nanosvg/nanosvgrast.h>
namespace sl {
namespace {
struct Symbol {
    const char* name;
    bool colored;
    const char* svg;
    Image tile{};
};
Symbol symbols[] = {
#include "ui/symbols.inc"
};
void prepare(Symbol& s) {
    std::string copy(s.svg);
    NSVGimage* doc=nsvgParse(copy.data(),"px",96);
    if(!doc)return;
    auto* r=nsvgCreateRasterizer();
    if(r){
        const int side=s.colored?96:64;
        Bytes pixels(side*side*4);
        float k=side/std::max(doc->width,doc->height);
        nsvgRasterize(r,doc,0,0,k,pixels.data(),side,side,4*side);
        nsvgDeleteRasterizer(r);
        s.tile={rgbaTexture(side,side,pixels.data()),side,side};
    }
    nsvgDelete(doc);
}
}
void symbol(const std::string& name,float cx,float cy,float side,Color tint){
    for(auto& s:symbols)if(name==s.name){
        if(!s.tile.id)prepare(s);
        paint(s.tile,cx-side*.5f,cy-side*.5f,side,side,s.colored?white:tint);
        return;
    }
}
void clearSymbols(){
    for(auto& s:symbols){releaseTexture(s.tile.id);s.tile={};}
}
}