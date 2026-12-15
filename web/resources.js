'use strict';
const MemorialStore=typeof module!=='undefined'?require('./memorial.js'):window.MemorialStore;
const ResourceTree=(()=>{
 const valid=/\.(?:webp|jpe?g|png|ogg|wav|mp3|m4a|woff2)$/i;
 const stem=s=>s.split('/').at(-1).replace(/\.[^.]+$/,'');
 const clean=s=>String(s||'').replaceAll('\\','/').replace(/^\.\//,'');
 const safe=s=>s&&!/[:?#\x00-\x1f]/.test(s)&&!s.split('/').some(x=>!x||x==='.'||x==='..');
 // Keep browser IPC below the handle limit. This cache is never exported.
 function cache(record){
  const parts=[],ranges=[];let offset=0;
  for(const [key,file] of record.entries){ranges.push([key,offset,file.size]);offset+=file.size;parts.push(file)}
  const chunks=[];
  for(let i=0;i<parts.length;i+=64)chunks.push(new Blob(parts.slice(i,i+64)));
  return {name:record.name,scope:record.scope,skeletons:record.skeletons,entries:ranges,cache:new Blob(chunks)};
 }
 function directory(name,entries){
  const files=new Map();
  for(const [key,file] of entries){
   if(!safe(key)||files.has(key.toLowerCase()))throw Error('资源重名或路径无效 '+key);
   files.set(key.toLowerCase(),file);
  }
  const json=async key=>{
   const item=files.get(key.toLowerCase());
   if(!item||item.size>32*1024*1024)throw Error('缺少或无法读取 '+key);
   return JSON.parse(await item.text());
  };
  // Older Android WebViews coerce an explicit undefined end to zero.
  function blob(k,type){
   const file=files.get(k.toLowerCase());
   return file?.slice(0,file.size,type);
  }
  return {files,json,blob,name};
 }
 async function open(record){
  if(record.cache)record={...record,entries:record.entries.map(([k,start,len])=>[k,record.cache.slice(start,start+len)])};
  const pack=directory(record.name,record.entries);
  if(pack.files.has('memorial.json'))return MemorialStore.open(pack,record);
  const d=pack.files.has('resources.json')?await pack.json('resources.json'):{};
  const m=pack.files.has('manifest.json')?await pack.json('manifest.json'):{};
  const obj=()=>Object.create(null);
  const meta={kind:'resources',title:d.title||record.name,stage:d.stage||{tracks:obj()},emotions:d.emotions,effectNames:d.effectNames,transitionNames:d.transitionNames,scope:d.scope||record.scope};
  for(const group of ['characters','backgrounds','popups','sounds','voices','music','effects'])meta[group]=Object.assign(obj(),d[group]);
  meta.stage.tracks=Object.assign(obj(),meta.stage.tracks);
  for(const [key] of record.entries){
   if(!valid.test(key))continue;
   const [folder]=key.toLowerCase().split('/'),id=stem(key);
   const group=({popups:'popups',bgs:'backgrounds',bg:'backgrounds',se:'sounds',sounds:'sounds',voices:'voices',music:'music',bgms:'music',effects:'effects'})[folder];
   if(group){
    meta[group][id]??=key;
    if(group==='music'&&/^theme_0*\d+$/i.test(id))meta.music[Number(id.slice(6))]??=key;
   }else if(folder==='cast'&&!d.stage)meta.characters[id]??={image:key};
  }
  for(const [field,target] of Object.entries({VoiceOverrides:'voices',SoundOverrides:'sounds',PopupOverrides:'popups',BgOverrides:'backgrounds',BgEffectOverrides:'effects',BgmOverrides:'music'})){
   for(const v of m[field]||[]){
    const path=clean(typeof v==='string'?v:v.Path||v.FilePath);
    if(!safe(path)||!pack.files.has(path.toLowerCase()))continue;
    const id=v.Identifier??v.Id??v.Name??stem(path);
    meta[target][id]=path;
    if(target==='music')meta.stage.tracks[id]=[+v.LoopStartTime||0,+v.LoopEndTime||0,Math.min(1,Math.max(0,Number(v.Volume??1)))];
   }
  }
  for(const v of m.CharacterOverrides||[]){
   const path=clean(v.SpinePortraitPath||v.PortraitPath);
   const skeleton=record.skeletons?.includes((path+'.skel').toLowerCase());
   const candidates=skeleton?[clean(v.SmallPortraitPath),clean(v.SmallPortraitPath)+'.png']:[path,path+'.png',path+'.webp'];
   const image=candidates.find(k=>valid.test(k)&&pack.files.has(k.toLowerCase()));
   const key=v.Identifier;
   if(key&&image&&!skeleton)meta.characters[key]={name:v.Name||key,image};
   else if(key&&skeleton)meta.characters[key]={name:v.Name||key,id:stem(path).replace(/_spr$/i,'').toLowerCase()};
  }
  return Object.assign(pack,{meta,record});
 }
 function split(files){
  const stories=[],groups=new Map(),paths=files.map(file=>[clean(file.webkitRelativePath||file.relativeName||file.name),file]);
  const memorials=MemorialStore.partition(paths);
  const roots=paths.filter(([p])=>/(^|\/)(resources|manifest)\.json$/i.test(p)).map(([p])=>p.slice(0,p.lastIndexOf('/')+1)).sort((a,b)=>b.length-a.length);
  const titles=new Set(paths.filter(([p])=>/\.(aap2?|slstory)$/i.test(p)).map(([p])=>stem(p)));
  for(const [p,file] of paths){
   if(!safe(p)||!file.size)continue;
   if(/\.(aap2?|slstory)$/i.test(p)){stories.push(file);continue}
   if(!valid.test(p)&&!p.toLowerCase().endsWith('.skel')&&!/(^|\/)(manifest\.json|resources\.json|rig\/[^/]+\.json)$/i.test(p))continue;
   let root=roots.find(r=>p.startsWith(r));
   if(root===undefined){
    const match=p.match(/^(.*?\/)?(?:cast|bg|bgs|music|se|sounds|voices|popups|bgms|effects|rig|face|ui|momo)\//i);
    if(!match)continue;
    root=match[1]||'';
   }
   const name=root.split('/').at(-2)||p.split('/')[0]||'Resources';
   const group=groups.get(root)||{name,entries:[],scope:titles.has(name)?name:undefined};
   const rel=p.slice(root.length);
   if(/\.skel$/i.test(p))(group.skeletons??=[]).push(rel.toLowerCase());
   else group.entries.push([rel,file]);
   groups.set(root,group);
  }
  return [...groups.values(),...stories,...memorials];
 }
 async function drop(items){
  const files=[];
  async function visit(e,prefix=''){
   if(e.isFile){
    const file=await new Promise((ok,fail)=>e.file(ok,fail));
    Object.defineProperty(file,'relativeName',{value:prefix+e.name});files.push(file);
   }else if(e.isDirectory){
    const reader=e.createReader();
    for(;;){
     const entries=await new Promise((ok,fail)=>reader.readEntries(ok,fail));
     if(!entries.length)break;
     for(const entry of entries)await visit(entry,prefix+e.name+'/');
    }
   }
  }
  for(const item of items)await visit(item);
  return files;
 }
 return {split,open,drop,cache};
})();
if(typeof module!=='undefined')module.exports=ResourceTree;
