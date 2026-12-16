'use strict';
// A session owns references to the files the user selected. Only small text
// indexes are read while scanning. Each scene has its own dependency list.
(function(){
 const labels=typeof module!=='undefined'&&module.exports?require('./memorial-names.js'):window.MemorialNames;
 const dir=path=>path.slice(0,path.lastIndexOf('/')+1);
 const name=path=>path.slice(path.lastIndexOf('/')+1);
 const compare=(a,b)=>a.key<b.key?-1:a.key>b.key?1:0;
 const event=/^([a-z0-9_-]+)_memoriallobby_[a-z0-9_-]+$/i;
 const fold=s=>s.toLowerCase().replace(/_/g,'');
 const alias=stem=>stem.replace(/_home(?:_teen)?$/i,'').replace(/^lobby(.+)_multi$/i,'$1');
 // Verified against the event strings in the supplied skeleton. No audio-folder copy is required.
 const eventOwners=new Map([['mashiroswimsuit','ch0061']]);
 const excluded=path=>/(?:^|\/)(?:_excluded_multi|\.git|node_modules|\.cache)(?:\/|$)/i.test(path);
 const modelName=path=>/^(?:.+_home(?:_teen)?|lobby.+_multi)\.skel$/i.test(name(path))&&!/(?:^|_)spr(?:_|\.)/i.test(name(path));
 const localName=file=>file.relativeName||file.webkitRelativePath||file.name;
 const locale={'ja-jp':'ja','zh-cn':'zh','ko-kr':'ko','_cn':'zh','_kr':'ko'};
 function clean(raw){
  if(typeof raw!=='string'||!raw||/[:?#%\x00-\x1f]/.test(raw))return '';
  const path=raw.replace(/\\/g,'/').replace(/^(?:\.\/)+/,'');
  return path.split('/').every(p=>p&&!/[. ]$/.test(p))?path:'';
 }
 function add(index,key,value){
  if(!index.has(key))index.set(key,[]);
  index.get(key).push(value);
 }
 // The folder picker can point at an entire project. Keep only model dependencies
 // and their sidecars. A packaged scene remains owned by MemorialStore.
 function select(input,{only=false}={}){
  const roots=new Set(),rows=[],pack=[],items=[],images=[];
  let mixed=false,handled=false;
  for(const file of input){
   const path=clean(localName(file));
   if(!path||excluded(path))continue;
   const key=path.toLowerCase();
   if(name(key)==='memorial.json')roots.add(dir(key));
   if(!only&&(/\.(slstory|aap2?)$/.test(key)||/^(resources|manifest|memorial)\.json$/.test(name(key))))mixed=true;
   rows.push({key,file});
  }
  function below(key,set){
   let p=dir(key);
   while(p&&!set.has(p))p=dir(p.slice(0,-1));
   return set.has(p);
  }
  const models=new Set(),folders=new Set(),tracks=[],metadata=[];
  for(const row of rows){
   const {key,file}=row;
   if(roots.size&&below(key,roots)){pack.push(file);continue}
   if(modelName(key)){
    models.add(key.slice(0,-5));folders.add(dir(key));items.push(file);handled=true;
   }else if(/^zh-cn\.ya?ml$/.test(name(key))||/(?:_memoriallobby_[a-z0-9_-]+|\/talk[_0-9][a-z0-9_-]*)\.(?:ogg|mp3)$/.test(key)){
    items.push(file);handled=true;
   }else if(name(key)==='characters.json'&&file.size<=2*1024*1024)metadata.push(file);
   else if(/^theme_\d+\.(?:ogg|mp3)$/.test(name(key))||/(?:^|\/)music\/\d+\.ogg$/.test(key))tracks.push(file);
   else if(/\.(?:atlas(?:\.txt)?|png|webp|jpe?g)$/.test(key))images.push(row);
  }
  if(only&&(tracks.length||metadata.length))handled=true;
  if(handled){
   for(const file of metadata)items.push(file);
   for(const file of tracks)items.push(file);
   for(const {file,key} of images){
    if(/\.atlas(?:\.txt)?$/.test(key)?models.has(key.replace(/\.atlas(?:\.txt)?$/,'')):below(key,folders))items.push(file);
   }
  }
  return {items,handled,remaining:only?pack:mixed||!handled?input:[]};
 }
 function indexFiles(files,issues,preferred){
  const index=new Map(),manifests=new Set();
  for(const file of files){
   const raw=localName(file);
   const path=clean(raw);
   if(!path){issues.push('已跳过不安全的文件路径 · '+String(raw).slice(0,120));continue}
   if(excluded(path))continue;
   const key=path.toLowerCase();
   if(name(key)==='memorial.json'){manifests.add(dir(key));continue}
   if(name(key)!=='characters.json'&&!/\.(skel|atlas(?:\.txt)?|png|webp|jpe?g|mp3|ogg|ya?ml)$/.test(key))continue;
   const manual=!!preferred?.(file),prior=index.get(key);
   if(prior&&prior.manual!==manual){
    if(manual)index.set(key,{path,key,file,manual});
   }else if(index.has(key)){
    if(index.get(key))issues.push('路径重名，已跳过 · '+path);
    index.set(key,null);
   }else index.set(key,{path,key,file,manual});
  }
  // A manifest owns its entire subtree, including any models/ subdirectory.
  for(const [key,item] of index){
   let folder=dir(key);
   while(folder&&!manifests.has(folder))folder=dir(folder.slice(0,-1));
   if(!item||manifests.has(folder))index.delete(key);
  }
  return index;
 }
 async function readText(item){
  if(item.file.size>32*1024*1024)throw Error('索引文件超过 32 MiB');
  try{return await item.file.text()}catch{throw Error('文件无法读取 · '+item.path)}
 }
 // Restrict YAML to plain event keys immediately below voice: and to
 // single-line strings. No tags, aliases, includes or general YAML loader.
 function scalar(raw){
  if(!raw||/^[!&*|>{[\]#%@`]/.test(raw))return '';
  if(raw.startsWith('"')){
   const quoted=raw.match(/^("(?:[^"\\]|\\.)*")\s*(?:#.*)?$/);
   if(quoted)try{return JSON.parse(quoted[1])}catch{}
   return '';
  }
  if(raw.startsWith("'")){
   const quoted=raw.match(/^'((?:[^']|'')*)'\s*(?:#.*)?$/);
   return quoted?quoted[1].replace(/''/g,"'"):'';
  }
  return raw.replace(/\s+#.*$/,'').trim();
 }
 const labelText=s=>typeof s==='string'&&s.length<=150&&!/[\0-\x1f]/.test(s)?s.trim():'';
 // A conflicting name is ambiguous. Never bind a caption to the next model in disk order.
 function unique(map,key,value){
  if(!key||!value)return;
  map.set(key,map.has(key)&&map.get(key)!==value?'':value);
 }
 function captions(text,localize){
  const result=new Map(),owners=new Map(),titles=[];
  let parent=-1,child=-1,inList=false,section,listIndent=-1;
  for(const line of text.replace(/^\uFEFF/,'').split(/\r\n?|\n/)){
   const s=line.trim();
   if(!s||s[0]==='#')continue;
   const indent=line.length-line.trimStart().length;
   if(!indent){
    inList=/^memorialLobbies\s*:/i.test(s);
    section=/^memorialLobbies\[(\d+)\]\s*:/i.exec(s)?.[1];
   }
   if(inList&&indent&&s.startsWith('-')){
    if(listIndent<0)listIndent=indent;
    if(indent===listIndent&&titles.length<4096)titles.push(scalar(/^-\s+name\s*:\s*(.*)$/i.exec(s)?.[1]));
    continue;
   }
   if(/^voice\s*:\s*(?:#.*)?$/i.test(s)){parent=indent;child=-1;continue}
   if(indent<=parent)parent=-1;
   if(parent<0)continue;
   if(child<0)child=indent;
   if(indent!==child)continue;
   const at=s.indexOf(':'),key=s.slice(0,at).trim().toLowerCase();
   const match=event.exec(key);
   if(at<1||!match)continue;
   if(section!==undefined)unique(owners,section,match[1]+'_home');
   const value=scalar(s.slice(at+1).trim());
   if(value)result.set(key,value);
  }
  titles.forEach((title,i)=>localize(owners.get(String(i)),title));
  return result;
 }
 // The animation supplies exact event names at playback. Prefixes only
 // narrow the candidate set, never match lines by their ordinal number.
 async function mediaIndex(items,issues){
  const byModel=new Map(),byFolder=new Map(),byEvent=new Map(),themes=new Map(),music=new Map();
  const viewerNames=new Map(),localized=new Map();
  function record(map,item,key,value){
   const title=labelText(value);
   if(!key||!title||title.toLowerCase()===key)return;
   const old=map.get(key);
   if(!old)map.set(key,{title,item});
   else if(old.title!==title)old.title='';
  }
  function register(row,owner){
   add(byEvent,row.event,row);
   const prefix=event.exec(row.event)?.[1];
   if(prefix)add(byModel,fold(prefix),row.event);
   if(owner)add(byModel,fold(alias(owner)),row.event);
  }
  for(const item of items){
   if(!item.file.size)continue;
   const base=name(item.key),folder=dir(item.key);
   if(base==='characters.json'){
    if(item.file.size>2*1024*1024)continue;
    let rows;
    try{rows=JSON.parse((await readText(item)).replace(/^\uFEFF/,''))?.characters}
    catch{continue} // Optional. Some project roots use this filename for unrelated data.
    if(Array.isArray(rows))for(const row of rows)record(viewerNames,item,labelText(row?.id).toLowerCase(),row?.name);
    continue;
   }
   if(/^zh-cn\.ya?ml$/.test(base)){
    try{
     for(const [key,text] of captions(await readText(item),(k,v)=>record(localized,item,k,v))){
      register({event:key,text,item,folder:folder.replace(/(?:src\/)?locales\/$/,'')});
     }
    }catch(e){issues.push(item.path+' · '+e.message)}
    continue;
   }
   const theme=base.match(/^theme_(\d+)\.(mp3|ogg)$/);
   if(theme){add(themes,folder,{item,id:Number(theme[1])});continue}
   if(/(?:^|\/)music\/$/.test(folder)&&/^\d+\.ogg$/.test(base)){
    add(music,Number(base.slice(0,-4)),item);continue;
   }
   const audio=base.match(/^([a-z0-9_-]+)\.(mp3|ogg)$/);
   if(!audio)continue;
   const key=audio[1],local=folder.match(/^(.*\/)?(ja-jp|zh-cn|ko-kr)\/$/);
   if(local&&(event.test(key)||/^talk[_0-9]/.test(key))){
    const owner=local[1]||'';
    add(byFolder,owner,key);
    register({event:key,item,lang:locale[local[2]],folder:owner});
    continue;
   }
   const viewer=folder.match(/^(.*\/)?audio\/(?:(_cn|_kr)\/)?([^/]+)\/$/)||folder.match(/^()(_cn|_kr)\/([^/]+)\/$/);
   if(viewer&&event.test(key)){
    register({event:key,item,lang:locale[viewer[2]]||'ja',folder:(viewer[1]||'')+'assets/'},viewer[3]);
   }else if(event.test(key)&&fold(event.exec(key)[1])===fold(name(folder.slice(0,-1)))){
    register({event:key,item,lang:'ja',folder});
   }
  }
  return {byModel,byFolder,byEvent,themes,music,localized,viewerNames};
 }
 function sceneName(stem,info,media,keep){
  const key=stem.toLowerCase(),known=labels[key];
  const valid=s=>{const v=labelText(s);return v.toLowerCase()===key?'':v};
  let title=valid(info.title),speaker=valid(info.speaker);
  const fullName=valid(info.fullName)||known?.fullName||'';
  // Older sidecars reused the name of a different Shiroko with the same family record.
  if(key==='shiroko_ridingsuit_home'&&title==='白子＊恐怖（骑行）'){
   title='';
   if(speaker==='白子＊恐怖')speaker='';
  }
  title||=known?.title||speaker||fullName;
  if(!known){
   const localized=media.localized.get(key),row=localized?.title?localized:media.viewerNames.get(key);
   // Keep the fallback for a later restart without the external index.
   if(row?.title)keep?.(row.item.file);
   title||=row?.title||stem;
  }
  if(!speaker&&title===known?.title)speaker=known.speaker;
  speaker||=title.replace(/(?:（[^（）]*）|\([^()]*\))$/,'').trim()||title;
  return {title,speaker,fullName};
 }
 function dialogue(media,folder,stem,include,keep){
  const voices={},subtitles={};
  const owner=fold(alias(stem)),alt=eventOwners.get(owner);
  const keys=new Set([...(media.byFolder.get(folder)||[]),...(media.byModel.get(owner)||[]),...(media.byModel.get(alt)||[])]);
  for(const key of keys){
   const selected=new Map();
   for(const row of media.byEvent.get(key)){
    const lang=row.lang||'text';
    // An explicit selection wins over the startup index. Only exact keys may fill a missing language.
    const rank=(row.item.manual?4:0)+(row.folder===folder?3:row.folder&&folder.startsWith(row.folder)?2:1);
    if((selected.get(lang)?.rank||0)<rank)selected.set(lang,{row,rank});
   }
   for(const [lang,{row}] of selected){
    if(lang==='text'){subtitles[key]=row.text;keep?.(row.item.file)}
    else (voices[key]??={})[lang]=include(row.item);
   }
  }
  return {voices,subtitles};
 }
 function chooseMusic(media,folder,bgm){
  const themes=media.themes.get(folder)||[],id=Number(bgm);
  if(!Number.isInteger(id)||id<1)return themes.length===1?themes[0].item:null;
  const theme=themes.find(t=>t.id===id);
  if(theme)return theme.item;
  const options=media.music.get(id)||[];
  if(options.length===1)return options[0];
  const selected=options.filter(i=>i.manual);
  if(selected.length===1)return selected[0];
  // When several libraries contain the same numbered track, use the
  // nearest ancestor's music directory; leave ambiguous siblings alone.
  let parent=folder;
  while(parent){
   const track=options.find(i=>dir(i.key)===parent+'music/');
   if(track)return track;
   parent=dir(parent.slice(0,-1));
  }
  return options.find(i=>dir(i.key)==='music/');
 }
 function atlasPages(text){
  const pages=[];
  let start=true;
  for(const line of text.split(/\r\n?|\n/)){
   const s=line.trim();
   if(!s){start=true;continue}
   if(!start)continue;
   if(!pages.length&&/^[\w-]+\s*:\s+/.test(s))continue;
   const page=clean(s);
   if(!page||!(/\.(png|webp|jpe?g)$/i.test(page)))throw Error('图集页路径无效 · '+s.slice(0,120));
   pages.push(page);start=false;
  }
  if(!pages.length)throw Error('图集没有贴图页');
  return pages;
 }
 function identifier(entry,ids){
  let hash=2166136261;
  for(let i=0;i<entry.key.length;i++)hash=Math.imul(hash^entry.key.charCodeAt(i),16777619);
  const base='loose-'+name(entry.key).slice(0,-5)+'-'+(hash>>>0).toString(36);
  let id=base;
  for(let i=2;ids.has(id);i++)id=base+'-'+i;
  ids.add(id);
  return id;
 }
 async function makeScene(entry,index,media,lookup,ids,keep){
  const folder=dir(entry.key),stem=name(entry.path).slice(0,-5),key=stem.toLowerCase();
  const atlas=index.get(folder+key+'.atlas')||index.get(folder+key+'.atlas.txt');
  if(!entry.file.size)throw Error('骨架文件为空');
  if(!atlas?.file.size)throw Error('缺少同名图集 .atlas 或 .atlas.txt');
  const files=new Map();
  function include(item,path=item.path){keep?.(item.file);files.set(path.toLowerCase(),item.file);return path}
  async function read(path){
   const file=files.get(clean(path).toLowerCase());
   if(!file)throw Error('场景中不存在该文件 · '+String(path).slice(0,120));
   return file.arrayBuffer();
  }
  const pages=atlasPages(await readText(atlas));
  for(const page of pages){
   const path=dir(atlas.path)+page,relative=path.toLowerCase();
   // Some exports keep PNG filenames in the atlas after WebP conversion.
   const image=index.get(relative)||index.get(relative.replace(/\.png$/,'.webp'));
   if(!image?.file.size)throw Error('缺少图集页 · '+page);
   include(image,path);
  }
  const info=lookup[key]||{},id=identifier(entry,ids);
  const {title,speaker,fullName}=sceneName(stem,info,media,keep);
  // Use the local hair/eye center for narrow screens. An explicit camera override wins.
  const focus=Number.isFinite(info.offset)?Math.max(0,Math.min(1,info.offset))*3012:
    (globalThis.MemorialFocus?.[key]??1506);
  const descriptor={
   version:1,id,title,speaker,interactive:true,
   model:{kind:'spine',entry:include(entry),atlas:include(atlas)},
   stage:{width:3012,height:1694.25,origin:[1506,1694.25],focus:[focus,800]},
   ...dialogue(media,folder,stem,include,keep)
  };
  const track=chooseMusic(media,folder,info.bgm);
  if(track)descriptor.music={path:include(track),volume:1};
  const source=/(?:^|\/)assets\/(?:[^/]+\/)?$/.test(folder)?'viewer':
   /(?:^|\/)l2d\/[^/]+\/$/.test(folder)||media.byFolder.has(folder)?'fish':'local';
  return {id,title,fullName,stem,source,manual:entry.manual,folder:dir(entry.path).slice(0,-1),descriptor,read,
   pageCount:pages.length,cnPages:pages.some(p=>/_CN(?:_|\.)/i.test(name(p)))};
 }
 async function scan(files,lookup={},options={}){
  const scenes=[],issues=[],index=indexFiles(files,issues,options.preferred);
  const items=[...index.values()].sort(compare);
  const models=items.filter(i=>modelName(i.key));
  if(!models.length)return {scenes,issues};
  const media=await mediaIndex(items,issues),ids=new Set(),counts=new Map();
  // Keep a small bounded number of local reads in flight and preserve list order.
  for(let i=0;i<models.length;i+=4){
   const batch=models.slice(i,i+4).map(entry=>makeScene(entry,index,media,lookup,ids,options.keep)
    .catch(e=>entry.path+' · '+e.message));
   for(const scene of await Promise.all(batch)){
    if(typeof scene==='string'){issues.push(scene);continue}
    scenes.push(scene);
    const key=scene.stem.toLowerCase();
    counts.set(key,(counts.get(key)||0)+1);
   }
  }
  if(!options.combine)for(const [key,count] of counts)if(count>1)issues.push(key+' 有 '+count+' 个来源，已分别列出');
  return {scenes,issues};
 }
 const api=Object.freeze({scan,select});
 if(typeof window!=='undefined')window.MemorialFolders=api;
 if(typeof module!=='undefined')module.exports=api;
})();
