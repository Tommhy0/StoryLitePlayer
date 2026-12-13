// The browser interpolates sampled Spine vertices. No live skeleton solver or network fetch.
window.portraits=(()=>{
 const cache=new Map(),jobs=new Map(),active=new Set(),pool=[];
 const unpack=text=>new Int16Array(Uint8Array.from(atob(text),c=>c.charCodeAt(0)).buffer);
 window.receiveRig=(id,[duration,n,faces,layers],url)=>{
  if(!jobs.has(id))return;
  const atlas=new Image();atlas.src=url;
  const parts=layers.map(([uv,indices,alpha,frames])=>({uv:unpack(uv),indices,alpha:alpha/255,v:unpack(frames)}));
  const data={duration,n,faces,parts,atlas};
  atlas.decode().then(()=>jobs.get(id)?.(data),()=>jobs.get(id)?.(null));
 };
 function get(id){
  if(cache.has(id))return cache.get(id);
  const p=new Promise(resolve=>{
   jobs.set(id,data=>{jobs.delete(id);resolve(data)});
   resourceJSON('rig/'+id+'.json').then(([name,mesh,url])=>{
    if(name!==id||!/^data:image\/webp;base64,/.test(url))throw Error('Invalid rig');
    window.receiveRig(name,mesh,url);
   }).catch(()=>jobs.get(id)?.(null));
  });
  cache.set(id,p);
  if(cache.size>(low?2:5))cache.delete(cache.keys().next().value);
  return p;
 }
 function renderer(){
  const canvas=document.createElement('canvas');
  const gl=canvas.getContext('webgl',{alpha:true,depth:false,antialias:false,premultipliedAlpha:true,powerPreference:'low-power',failIfMajorPerformanceCaveat:true});
  if(!gl)return null;
  const prog=gl.createProgram();
  function shader(type,code){
   const s=gl.createShader(type);gl.shaderSource(s,code);gl.compileShader(s);
   if(!gl.getShaderParameter(s,gl.COMPILE_STATUS))throw Error(gl.getShaderInfoLog(s));
   gl.attachShader(prog,s);
  }
  shader(gl.VERTEX_SHADER,'attribute vec2 xy,uv;attribute float alpha;varying vec2 tc;varying float a;void main(){gl_Position=vec4(xy,0.,1.);tc=uv;a=alpha;}');
  shader(gl.FRAGMENT_SHADER,'precision mediump float;uniform sampler2D tex;varying vec2 tc;varying float a;void main(){gl_FragColor=texture2D(tex,tc)*a;}');
  gl.linkProgram(prog);gl.useProgram(prog);
  gl.bindBuffer(gl.ARRAY_BUFFER,gl.createBuffer());
  for(const [key,count,offset] of [['xy',2,0],['uv',2,8],['alpha',1,16]]){
   const loc=gl.getAttribLocation(prog,key);gl.enableVertexAttribArray(loc);gl.vertexAttribPointer(loc,count,gl.FLOAT,false,20,offset);
  }
  gl.enable(gl.BLEND);gl.blendFunc(gl.ONE,gl.ONE_MINUS_SRC_ALPHA);
  gl.pixelStorei(gl.UNPACK_PREMULTIPLY_ALPHA_WEBGL,true);
  gl.bindTexture(gl.TEXTURE_2D,gl.createTexture());
  for(const dim of [gl.TEXTURE_WRAP_S,gl.TEXTURE_WRAP_T])gl.texParameteri(gl.TEXTURE_2D,dim,gl.CLAMP_TO_EDGE);
  gl.texParameteri(gl.TEXTURE_2D,gl.TEXTURE_MIN_FILTER,gl.LINEAR);
  let buf=new Float32Array(4096);
  return {canvas,bind(image,w,h){
   const scale=Math.min(1,(low?640:1050)/h,(low?640:1024)/w);
   canvas.width=Math.round(w*scale);canvas.height=Math.round(h*scale);
   gl.viewport(0,0,canvas.width,canvas.height);
   gl.texImage2D(gl.TEXTURE_2D,0,gl.RGBA,gl.RGBA,gl.UNSIGNED_BYTE,image);
  },draw(data,f,t,w,h){
   const {parts,n,duration,faces}=data;
   const time=(t%duration)*n/duration,prev=Math.floor(time),a=time-prev;
   let p=0;
   for(const idx of faces[f]){
    const {uv,indices,alpha,v}=parts[idx],len=uv.length;
    const j=v.length===len?0:prev*len,k=v.length===len?0:((prev+1)%n)*len;
    if(p+indices.length*5>buf.length){
     const larger=new Float32Array((p+indices.length*5)*2);larger.set(buf);buf=larger;
    }
    for(const index of indices){
     const i=index*2;
     buf[p++]=(v[j+i]*(1-a)+v[k+i]*a)/(4*w)-1;
     buf[p++]=1-(v[j+i+1]*(1-a)+v[k+i+1]*a)/(4*h);
     buf[p++]=uv[i]/16384;buf[p++]=uv[i+1]/16384;buf[p++]=alpha;
    }
   }
   gl.clear(gl.COLOR_BUFFER_BIT);gl.bufferData(gl.ARRAY_BUFFER,buf.subarray(0,p),gl.DYNAMIC_DRAW);
   gl.drawArrays(gl.TRIANGLES,0,p/5);
  },release(){
   canvas.remove();canvas.width=canvas.height=1;
   gl.texImage2D(gl.TEXTURE_2D,0,gl.RGBA,1,1,0,gl.RGBA,gl.UNSIGNED_BYTE,null);
   if(!gl.isContextLost())pool.push(this);
  }};
 }
 let raf=0,available=true;
 function tick(now){
  raf=0;
  for(const o of active){
   if(!o.host.isConnected||o.host.closest('[hidden]')){o.dispose();continue}
   if(now-o.last<(o.bright?32:64))continue;
   if(now>o.blink+145)o.blink=now+2600+Math.random()*3400;
   const f=now>=o.blink&&o.face!=='99'&&o.data.faces.blink?'blink':o.face;
   o.draw(f,now);o.last=now;
  }
  if(active.size)raf=requestAnimationFrame(tick);
 }
 async function attach(host,id,face,bright){
  if(!available||!stageAssets.faces[id].motion||active.size>=(low?1:3))return;
  const data=await get(id);
  if(!data||!host.isConnected||host.dataset.live!=='1'||active.size>=(low?1:3)||host.rig)return;
  const info=stageAssets.faces[id], [,,w,h]=info.box;
  const gpu=pool.pop()||renderer();
  if(!gpu){available=false;return}
  const start=performance.now(),offset=Math.random()*data.duration;
  const obj={host,data,last:0,blink:start+1300+Math.random()*2400,
   draw(f,t){gpu.draw(data,data.faces[f]?f:info.base,t-start+offset,w,h)},
   update(f,b){this.face=f;this.bright=b;this.draw(f,performance.now())},
   dispose(){if(!active.delete(this))return;host.rig=null;host.classList.remove('rigged');gpu.canvas.onwebglcontextlost=null;gpu.release()}
  };
  gpu.canvas.onwebglcontextlost=()=>{obj.dispose();available=false};
  try{
   gpu.bind(data.atlas,w,h);
   obj.update(host.dataset.face||face,host.dataset.bright==='1');
   host.append(gpu.canvas);host.rig=obj;host.classList.add('rigged');active.add(obj);
   if(!raf)raf=requestAnimationFrame(tick);
  }catch{gpu.release();available=false}
 }
 function clear(){for(const o of active)o.dispose();cache.clear();cancelAnimationFrame(raf);raf=0}
 return {attach,clear};
})();
