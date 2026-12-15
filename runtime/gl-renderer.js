// A single transparent surface draws the complete skeleton. Keep the caller's
// 2D canvas for backgrounds, transitions and the software path on older drivers.
import {BlendMode, ClippingAttachment, MeshAttachment, RegionAttachment} from "@esotericsoftware/spine-core";

const stride=11;
const corners=[0,1,2,2,3,0];
let spare=null;
function program(gl) {
  const p=gl.createProgram();
  function add(kind,source) {
    const s=gl.createShader(kind);
    gl.shaderSource(s,source);gl.compileShader(s);
    gl.attachShader(p,s);gl.deleteShader(s);
  }
  const precision=gl.getShaderPrecisionFormat(gl.FRAGMENT_SHADER,gl.HIGH_FLOAT)?.precision?"highp":"mediump";
  add(gl.VERTEX_SHADER, `
    attribute vec2 xy,uv;
    attribute vec4 light;
    attribute vec3 dark;
    uniform vec3 px,py;
    varying ${precision} vec2 tc;
    varying lowp vec4 tint;
    varying lowp vec3 shade;
    void main(){
      vec3 v=vec3(xy,1.);
      gl_Position=vec4(dot(px,v),dot(py,v),0.,1.);
      tc=uv;tint=light;shade=dark;
    }`);
  add(gl.FRAGMENT_SHADER,`
    precision mediump float;
    uniform sampler2D atlas;
    uniform float straight;
    varying ${precision} vec2 tc;
    varying lowp vec4 tint;
    varying lowp vec3 shade;
    void main(){
      vec4 t=texture2D(atlas,tc);
      vec3 c=t.rgb*mix(1.,t.a,straight);
      gl_FragColor=vec4(c*tint.rgb+(t.aaa-c)*shade,t.a)*tint.a;
    }`);
  gl.linkProgram(p);
  if(!gl.getProgramParameter(p,gl.LINK_STATUS)){
    gl.deleteProgram(p);throw Error("WebGL 着色器不可用");
  }
  gl.useProgram(p);
  return p;
}

function device(){
  const surface=document.createElement("canvas");
  surface.width=surface.height=1;
  const gl=surface.getContext("webgl",{alpha:true,stencil:true,antialias:false,depth:false,
    premultipliedAlpha:true,preserveDrawingBuffer:false,failIfMajorPerformanceCaveat:true,powerPreference:"low-power"});
  if(!gl||!gl.getContextAttributes()?.stencil)return null;
  const pr=program(gl),buffer=gl.createBuffer();
  const uniform=k=>gl.getUniformLocation(pr,k);
  const xformX=uniform("px"),xformY=uniform("py"),straight=uniform("straight");
  const maxSize=gl.getParameter(gl.MAX_TEXTURE_SIZE);
  const pages=new Map();
  gl.bindBuffer(gl.ARRAY_BUFFER,buffer);
  for(const [name,n,offset] of [["xy",2,0],["uv",2,2],["light",4,4],["dark",3,8]]){
    const at=gl.getAttribLocation(pr,name);
    gl.enableVertexAttribArray(at);
    gl.vertexAttribPointer(at,n,gl.FLOAT,false,stride*4,offset*4);
  }
  gl.enable(gl.BLEND);
  gl.pixelStorei(gl.UNPACK_PREMULTIPLY_ALPHA_WEBGL,false);
  gl.pixelStorei(gl.UNPACK_COLORSPACE_CONVERSION_WEBGL,gl.NONE);
  gl.clearColor(0,0,0,0);gl.clearStencil(0);
  let buf=new Float32Array(4096*stride),used=0,lastPage=null,lastBlend=-1;
  function upload(page,image){
    if(page.width>maxSize||page.height>maxSize)throw Error("图集页超过显卡纹理上限");
    const t=gl.createTexture();pages.set(page,t);gl.bindTexture(gl.TEXTURE_2D,t);
    for(const k of [gl.TEXTURE_WRAP_S,gl.TEXTURE_WRAP_T])gl.texParameteri(gl.TEXTURE_2D,k,gl.CLAMP_TO_EDGE);
    for(const k of [gl.TEXTURE_MIN_FILTER,gl.TEXTURE_MAG_FILTER])gl.texParameteri(gl.TEXTURE_2D,k,gl.LINEAR);
    gl.texImage2D(gl.TEXTURE_2D,0,gl.RGBA,gl.RGBA,gl.UNSIGNED_BYTE,image);
    if(gl.getError()!==gl.NO_ERROR)throw Error("纹理载入失败");
  }
  function flush(){
    if(!used)return;
    gl.bufferData(gl.ARRAY_BUFFER,buf.subarray(0,used),gl.STREAM_DRAW);
    gl.drawArrays(gl.TRIANGLES,0,used/stride);used=0;
  }
  function bind(page,blend){
    if(page!==lastPage){
      flush();lastPage=page;
      gl.bindTexture(gl.TEXTURE_2D,pages.get(page));
      gl.uniform1f(straight,page.pma?0:1);
    }
    if(blend!==lastBlend){
      flush();lastBlend=blend;
      let a=gl.ONE,b=gl.ONE_MINUS_SRC_ALPHA;
      if(blend===BlendMode.Additive)b=gl.ONE;
      if(blend===BlendMode.Multiply)a=gl.DST_COLOR;
      if(blend===BlendMode.Screen)b=gl.ONE_MINUS_SRC_COLOR;
      gl.blendFuncSeparate(a,b,gl.ONE,gl.ONE_MINUS_SRC_ALPHA);
    }
  }
  function room(n){
    if(n>buf.length/stride){
      if(n>524288)throw Error("单个网格过大");
      flush();buf=new Float32Array(n*stride);
    }else if(used+n*stride>buf.length)flush();
  }
  // Stencil parity handles concave clip outlines without a CPU polygon cut per triangle.
  function startClip(p,count){
    flush();if(!lastPage)bind(pages.keys().next().value,BlendMode.Normal);
    room(count);gl.enable(gl.STENCIL_TEST);gl.stencilMask(1);
    gl.clear(gl.STENCIL_BUFFER_BIT);
    gl.colorMask(false,false,false,false);
    gl.stencilFunc(gl.ALWAYS,1,1);gl.stencilOp(gl.KEEP,gl.KEEP,gl.INVERT);
    for(let i=0;i<count;i++){buf[stride*i]=p[2*i];buf[stride*i+1]=p[2*i+1]}
    gl.bufferData(gl.ARRAY_BUFFER,buf.subarray(0,count*stride),gl.STREAM_DRAW);
    gl.drawArrays(gl.TRIANGLE_FAN,0,count);
    gl.colorMask(true,true,true,true);gl.stencilMask(0);
    gl.stencilFunc(gl.EQUAL,1,1);gl.stencilOp(gl.KEEP,gl.KEEP,gl.KEEP);
  }
  function draw(ctx,skeleton,p){
    if(gl.isContextLost())throw Error("显卡上下文已释放，请重新选择本场景");
    const w=ctx.canvas.width,h=ctx.canvas.height;
    if(w!==surface.width||h!==surface.height){surface.width=w;surface.height=h}
    gl.viewport(0,0,w,h);
    gl.disable(gl.STENCIL_TEST);gl.clear(gl.COLOR_BUFFER_BIT);
    const m=ctx.getTransform(),cx=2/w,cy=-2/h;
    gl.uniform3f(xformX,cx*m.a,-cx*m.c,cx*m.e-1);
    gl.uniform3f(xformY,cy*m.b,-cy*m.d,cy*m.f+1);
    const color=skeleton.color;
    let clip=null;
    for(const slot of skeleton.drawOrder){
      const a=slot.bone.active&&slot.getAttachment();
      if(!clip&&a instanceof ClippingAttachment){
        a.computeWorldVertices(slot,0,a.worldVerticesLength,p,0,2);
        startClip(p,a.worldVerticesLength/2);clip=a;
      }else if(a instanceof RegionAttachment||a instanceof MeshAttachment){
        const alpha=color.a*slot.color.a*a.color.a;
        if(alpha>0){
          const mesh=a instanceof MeshAttachment;
          if(mesh)a.computeWorldVertices(slot,0,a.worldVerticesLength,p,0,2);
          else a.computeWorldVertices(slot,p,0,2);
          const r=a.region,tri=mesh?a.triangles:corners,uv=a.uvs;
          bind(r.page,slot.data.blendMode);room(tri.length);
          const red=color.r*slot.color.r*a.color.r,green=color.g*slot.color.g*a.color.g,blue=color.b*slot.color.b*a.color.b;
          const dark=slot.darkColor,dr=dark?.r||0,dg=dark?.g||0,db=dark?.b||0;
          const tl=(2+r.degrees/45)&7;
          let j=used;
          for(let k=0;k<tri.length;k++){
            const i=tri[k],idx=mesh?2*i:(tl+i*2)&7;
            buf[j++]=p[idx];buf[j++]=p[idx+1];
            buf[j++]=mesh?uv[idx]:(i===1||i===2?r.u2:r.u);
            buf[j++]=mesh?uv[idx+1]:(i>1?r.v2:r.v);
            buf[j++]=red;buf[j++]=green;buf[j++]=blue;buf[j++]=alpha;
            buf[j++]=dr;buf[j++]=dg;buf[j++]=db;
          }
          used=j;
        }
      }
      if(clip&&clip.endSlot===slot.data){flush();gl.disable(gl.STENCIL_TEST);clip=null}
    }
    flush();
    ctx.save();ctx.resetTransform();ctx.drawImage(surface,0,0);ctx.restore();
  }
  return {upload,draw,valid:()=>!gl.isContextLost(),dispose(){
    for(const tex of pages.values())gl.deleteTexture(tex);
    pages.clear();used=0;lastPage=null;lastBlend=-1;
    surface.width=surface.height=1;
    if(!gl.isContextLost()&&!spare){
      if(buf.length>stride*8192)buf=new Float32Array(4096*stride);
      gl.bufferData(gl.ARRAY_BUFFER,4,gl.STREAM_DRAW);
      spare=this;
    }else{gl.deleteBuffer(buffer);gl.deleteProgram(pr)}
  }};
}
export function acquireRenderer(){
  const cached=spare;spare=null;
  try{return cached?.valid()?cached:device()}catch{return null}
}