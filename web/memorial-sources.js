'use strict';
// A loose directory is a read-only session mount. Never persist its media to the story database.
window.MemorySources=(()=>{
 const files=new Map(),linked=new Map();
 const path=f=>(f.relativeName||f.webkitRelativePath||f.name||'').replaceAll('\\','/');
 let issues=[],revision=0,used=new Set();
 // Pick one complete model per filename, keeping its own skeleton, atlas and
 // textures together. Supplemental voices and music remain read-only references.
 const rank=sc=>(sc.manual?4:0)+({pack:3,viewer:2,fish:1}[sc.source]||0);
 function merge(a,b){
  if(rank(b)>rank(a))[a,b]=[b,a];
  const base=a.descriptor,other=b.descriptor;
  const descriptor={...base,subtitles:{...other.subtitles,...base.subtitles},voices:{...base.voices}};
  const fallback=new Set();
  for(const [key,row] of Object.entries(other.voices||{})){
   const merged={...descriptor.voices[key]};
   for(const [lang,file] of Object.entries(row))if(!merged[lang]){merged[lang]=file;fallback.add(file)}
   descriptor.voices[key]=merged;
  }
  if(!base.music&&other.music){descriptor.music=other.music;fallback.add(other.music.path)}
  return {...a,descriptor,read:p=>fallback.has(p)?b.read(p):a.read(p)};
 }
 function distinct(scenes){
  const byName=new Map();
  for(const sc of scenes){
   // Custom packs may all use "model.json"; their IDs are intentionally distinct.
   const key=/(?:_home(?:_teen)?|_multi)$/i.test(sc.stem)?sc.stem.toLowerCase():'pack:'+sc.id;
   byName.set(key,byName.has(key)?merge(byName.get(key),sc):sc);
  }
  return [...byName.values()];
 }
 async function scan(){
  const stamp=++revision;
  const manual=new Set(),kept=new Set();
  for(const [k,f] of files)if(k.startsWith('picked:'))manual.add(f);
  const {scenes,issues:errors}=await MemorialFolders.scan(files.values(),MemorialCatalog,{
   preferred:f=>manual.has(f),combine:true,keep:f=>{if(manual.has(f))kept.add(f)}
  });
  if(stamp!==revision)return;
  // Discard unrelated art in the same folder. Retain audio-only selections so
  // that a model subsequently picked during this session can resolve them.
  for(const [k,f] of files)if(manual.has(f)&&!kept.has(f)&&/\.(png|webp|jpe?g)$/i.test(k))files.delete(k);
  used=kept;
  issues=errors;linked.clear();
  for(const sc of distinct(scenes)){
   sc.descriptor.cnPages=sc.cnPages;
   linked.set(sc.id,sc);
  }
 }
 async function attach(input,options={}){
  const {items,remaining,handled}=MemorialFolders.select(input,options);
  if(!handled)return {remaining,handled};
  for(const f of items)files.set('picked:'+path(f),f);
  await scan();
  return {remaining,handled};
 }
 function nativeLinks(){
  const records=[];
  for(const [key,f] of files)if(key.startsWith('picked:')&&f.native&&f.record&&used.has(f))records.push(f.record);
  return records;
 }
 async function list(){
  const rows=[...linked.values()].map(sc=>{
   if(sc.descriptor.music)return sc;
   const id=MemorialCatalog[sc.stem.toLowerCase()]?.bgm;
   const key='music/'+id+'.ogg';
   const source=id&&sources.get(key);
   if(!source)return sc;
   const descriptor={...sc.descriptor,music:{path:key,volume:1}};
   return {...sc,descriptor,read:p=>p===key?source[0].blob(source[1],'audio/ogg').arrayBuffer():sc.read(p)};
  });
  for(const meta of await StoryLiteMemorial.list()){
   if(meta.kind!=='spine')continue;
   const descriptor=await StoryLiteMemorial.get(meta.id);
   const stem=descriptor.model.entry.split('/').pop().replace(/\.(json|skel)$/i,'');
   rows.push({...meta,source:'pack',manual:true,stem,descriptor,read:p=>StoryLiteMemorial.read(meta.id,p)});
  }
  return distinct(rows);
 }
 function match(sc,key){
  const normalize=x=>String(x??'').toLowerCase().replaceAll('_','');
  return normalize(sc.stem)===normalize(key);
 }
 async function find(key){return (await list()).find(sc=>match(sc,key))}
 const available=()=>[...linked.values()];
 function detach(){
  for(const key of [...files.keys()])if(key.startsWith('picked:'))files.delete(key);
  return scan();
 }
 return Object.freeze({list,attach,rescan:scan,find,available,detach,nativeLinks,
  get hasManual(){return [...files.keys()].some(k=>k.startsWith('picked:'))},
  get issues(){return issues.slice()}});
})();
