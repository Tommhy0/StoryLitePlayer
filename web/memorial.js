'use strict';
// Private storage adapter. Rendering and audio live in memorial-view.js.
(function(){
 const safe=s=>typeof s==='string'&&s.length>0&&s.length<=512&&!/[:?#\\%\x00-\x1f]/.test(s)&&
  s.split('/').every(p=>p&&p!=='.'&&p!=='..'&&!/[. ]$/.test(p));
 const allowed=/\.(?:json|moc3|skel|atlas|atlas\.txt|png|webp|jpe?g|ogg|wav|mp3|m4a)$/i;
 const fail=message=>{throw Error('记忆大厅 · '+message)};
 function partition(paths){
  const roots=new Map();
  for(const [path] of paths){
   if(!/(^|\/)memorial\.json$/i.test(path)||!safe(path))continue;
   const prefix=path.slice(0,path.lastIndexOf('/')+1);
   const id=prefix.split('/').at(-2);
   if(!id||id.toLowerCase()==='memorial')fail('每个场景须放在单独目录内');
   roots.set(prefix,{name:'memorial/'+id,entries:[]});
  }
  if(!roots.size)return [];
  const rest=[];
  for(const item of paths){
   const [path,file]=item;
   let prefix=path.slice(0,path.lastIndexOf('/')+1);
   while(prefix&&!roots.has(prefix))prefix=prefix.slice(0,prefix.lastIndexOf('/',prefix.length-2)+1);
   if(!prefix){rest.push(item);continue}
   const relative=path.slice(prefix.length);
   if(!safe(relative))fail('文件路径越界');
   if(allowed.test(relative)&&file.size>0)roots.get(prefix).entries.push([relative,file]);
  }
  paths.length=0;
  for(const entry of rest)paths.push(entry);
  return [...roots.values()];
 }
 async function open(pack,record){
  const source=pack.files.get('memorial.json');
  if(!source||source.size>256*1024)fail('索引缺失或超过 256 KiB');
  const d=await pack.json('memorial.json');
  if(d?.version!==1||!safe(d.id)||d.id.includes('/')||record.name!=='memorial/'+d.id)fail('版本或目录 ID 不匹配');
  function requirePath(path,format){
   if(!safe(path)||!format.test(path)||!pack.files.has(path.toLowerCase()))fail('缺少文件或路径无效 · '+String(path).slice(0,100));
   return path;
  }
  const model=d.model;
  if(model?.kind==='cubism')requirePath(model.entry,/\.model3\.json$/i);
  else if(model?.kind==='spine'){
   requirePath(model.entry,/\.(skel|json)$/i);
   requirePath(model.atlas,/\.atlas(\.txt)?$/i);
  }else fail('模型类型应为 cubism 或 spine');
  if(d.background!=null)requirePath(d.background,/\.(png|webp|jpe?g)$/i);
  const stage=d.stage;
  if(stage!=null){
   const tuple=(v,n)=>Array.isArray(v)&&v.length===n&&v.every(Number.isFinite);
   if(![stage.width,stage.height].every(x=>Number.isFinite(x)&&x>0)||!tuple(stage.origin,2)||
      stage.focus!=null&&!tuple(stage.focus,2)||stage.head!=null&&(!tuple(stage.head,4)||stage.head[2]<=0||stage.head[3]<=0)||
      stage.eyes!=null&&(!Array.isArray(stage.eyes)||!stage.eyes.every(n=>typeof n==='string')))fail('场景坐标无效');
  }
  const audio=/\.(ogg|mp3|wav|m4a)$/i;
  if(d.patVoice!=null)requirePath(d.patVoice,audio);
  if(d.dialogue!=null){
   if(!Array.isArray(d.dialogue)||!d.dialogue.every(c=>c&&typeof c==='object'&&!Array.isArray(c)))fail('对话清单无效');
   for(const cue of d.dialogue)if(cue.voice!=null)requirePath(cue.voice,audio);
  }
  const music=d.music;
  if(music!=null){
   requirePath(music.path,audio);
   if(music.volume!=null&&(!Number.isFinite(music.volume)||music.volume<0||music.volume>1))fail('音量应为 0 至 1');
   const start=music.loopStart??0,end=music.loopEnd;
   if(!Number.isFinite(start)||start<0||end!=null&&(!Number.isFinite(end)||end<=start))fail('音乐循环区间无效');
  }
  if(d.files!=null){
   if(!Array.isArray(d.files))fail('附属文件清单无效');
   for(const p of d.files)requirePath(p,allowed);
  }
  const title=typeof d.title==='string'&&d.title.trim()?d.title.trim():d.id;
  return {...pack,record,descriptor:{...d,title},meta:{kind:'memorial',id:d.id,title}};
 }
 function api(packs,ready){
  const find=id=>{
   const p=packs.get('dir/memorial/'+id);
   if(!p||p.meta.kind!=='memorial'||p.meta.id!==id)fail('场景不存在');
   return p;
  };
  return Object.freeze({
   async list(){
    await ready;
    return [...packs.values()].filter(p=>p.meta.kind==='memorial').map(p=>({id:p.meta.id,title:p.meta.title,kind:p.descriptor.model.kind,hasMusic:!!p.descriptor.music}));
   },
   async get(id){await ready;return JSON.parse(JSON.stringify(find(id).descriptor))},
   async read(id,path){
    await ready;
    if(!safe(path)||!allowed.test(path))fail('文件路径无效');
    const file=find(id).blob(path,'application/octet-stream');
    if(!file)fail('文件不存在');
    return file.arrayBuffer();
   }
  });
 }
 const store=Object.freeze({partition,open,api});
 if(typeof module!=='undefined')module.exports=store;else window.MemorialStore=store;
})();
