'use strict';
// SLS2 indexes independently compressed episodes. Bytes are never interpreted as code.
const Compiled=(()=>{
 const decoder=new TextDecoder('utf-8',{fatal:true}),encoder=new TextEncoder();
 const max=32*1024*1024;
 function requireValue(ok,message='SLS2 内容或索引损坏'){if(!ok)throw Error(message)}
 const checkText=s=>typeof s==='string'&&!!s.trim();
 function noMedia(value){
  if(typeof value==='string')requireValue(!/^\s*data:|^[\s]*https?:\/\//i.test(value),'剧情只能引用本地资源键');
  if(value&&typeof value==='object')for(const [key,v] of Object.entries(value)){
   requireValue(!['files','image','base64','bytes','audioData','dataUrl','assets'].includes(key),'剧情不能内嵌媒体');noMedia(v);
  }
 }
 function plan(ep){
  const graph=(typeof module!=='undefined'?require('./formats.js'):StoryFormat).graph(ep);
  const ids=new Map([...graph.keys()].map((key,i)=>[key,i]));
  return [ids.get(ep.start),ep.nodes.map(n=>[
   n.lines||[],n.next==null?-1:ids.get(n.next),
   (n.options||[]).map(o=>[o.text,ids.get(o.to),!!o.default])
  ])];
 }
 function unpack(title,[first,code]){
  const ep={title,start:String(first),nodes:code.map(([lines,next,opts],i)=>({
   id:String(i),lines,next:next===-1?undefined:String(next),
   options:opts.length?opts.map(([text,to,def])=>({text,to:String(to),default:def})):undefined
  }))};
  (typeof module!=='undefined'?require('./formats.js'):StoryFormat).graph(ep);return ep;
 }
 async function compile(d){
  requireValue(!d.catalog&&['fan','official'].includes(d.kind)&&Array.isArray(d.episodes)&&d.episodes.length,'请选择独立故事');
  requireValue(checkText(d.title)&&(!d.reader||checkText(d.reader)),'缺少故事标题');
  const header={version:2,title:d.title,kind:d.kind,reader:d.reader,project:d.project,episodes:[],blocks:{}};
  const parts=[];let off=0;
  for(const [i,ep] of d.episodes.entries()){
   const key='episode/'+i,code=plan(ep);
   noMedia(code);
   const bytes=encoder.encode(JSON.stringify(code));
   requireValue(bytes.length<=max,'单话超过 32 MiB');
   const gz=await new Response(new Blob([bytes]).stream().pipeThrough(new CompressionStream('gzip'))).blob();
   header.episodes.push({title:ep.title,key});
   header.blocks[key]=[off,gz.size,bytes.length];off+=gz.size;parts.push(gz);
  }
  noMedia(header);
  const h=encoder.encode(JSON.stringify(header)),size=new DataView(new ArrayBuffer(4));
  requireValue(h.length<=max);size.setUint32(0,h.length,true);
  return new Blob(['SLS2',size,h,...parts],{type:'application/octet-stream'});
 }
 async function open(file,base){
  requireValue(base<=file.size&&base<=max+8);
  const meta=JSON.parse(decoder.decode(await file.slice(8,base).arrayBuffer()));
  requireValue(meta.version===2&&checkText(meta.title)&&['fan','official'].includes(meta.kind)&&!meta.files&&!meta.catalog);
  noMedia(meta);
  const index=new Map();let end=base;
  for(const [key,range] of Object.entries(meta.blocks)){
   const [off,len,size]=range;
   requireValue([off,len,size].every(Number.isSafeInteger)&&base+off===end&&len>0&&len<=max+65536&&size>0&&size<=max);
   index.set(key,[end,end+len,size]);end+=len;
  }
  requireValue(end===file.size);
  if(meta.section!==undefined){
   requireValue([...index.keys()].every(k=>/^(story|momo)\/\d+\.json$/.test(k)),'非法剧情块');
   requireValue(meta.kind==='official'&&[0,1,2].includes(meta.section)&&Array.isArray(meta.volumes)&&meta.volumes.length);
   for(const v of meta.volumes){
    requireValue(checkText(v.key)&&checkText(v.name)&&Array.isArray(v.items)&&v.items.length);
    for(const ep of v.items){
     requireValue(Number.isSafeInteger(ep[0])&&typeof ep[1]==='string'&&typeof ep[2]==='string'&&index.has('story/'+ep[0]+'.json'));
     if(ep[4])requireValue(index.has('momo/'+v.key+'.json'));
    }
   }
  }else{
   requireValue(Array.isArray(meta.episodes)&&meta.episodes.length);
   requireValue(meta.episodes.length===index.size);
   for(const [i,ep] of meta.episodes.entries())requireValue(checkText(ep.title)&&ep.key==='episode/'+i&&index.has(ep.key));
  }
  const cache=new Map();
  async function json(key){
   if(cache.has(key))return cache.get(key);
   requireValue(index.has(key),'缺少剧情块 '+key);
   const [a,b,size]=index.get(key);
   const stream=file.slice(a,b).stream().pipeThrough(new DecompressionStream('gzip'));
   const bytes=new Uint8Array(size);let count=0;
   const reader=stream.getReader();
   try{
    for(;;){
     const {value,done}=await reader.read();if(done)break;
     requireValue(count+value.length<=size);bytes.set(value,count);count+=value.length;
    }
   }finally{await reader.cancel().catch(()=>{})}
   requireValue(count===size);
   const data=JSON.parse(decoder.decode(bytes));
   if(meta.episodes)noMedia(data);
   const limit=typeof low!=='undefined'&&low?1:2;
   if(cache.size>=limit)cache.delete(cache.keys().next().value);
   if(size<1024*1024)cache.set(key,data);
   return data;
  }
  async function episode(i){
   const ep=meta.episodes[i];
   return unpack(ep.title,await json(ep.key));
  }
  return {meta,files:new Map(),file,json,episode:meta.episodes?episode:undefined,index,cache};
 }
 return {open,compile,plan,unpack};
})();
if(typeof module!=='undefined')module.exports=Compiled;
