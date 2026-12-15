'use strict';
const packs=new Map(),books=$('books'),statusLine=$('status');
let selection=null,db;
function report(s){statusLine.textContent=s}
function shared(p){
 const id=p.file?.name.replace(/\.[^.]+$/,'');
 return [...packs.values()].filter(q=>q!==p&&(q.meta.catalog||q.meta.kind==='resources')&&(!q.meta.scope||q.meta.scope===id||q.meta.scope===p.meta.title||q.meta.scope===p.meta.project))
 .sort((a,b)=>Number(!!a.meta.scope)-Number(!!b.meta.scope)||Number(!!a.record)-Number(!!b.record)||Number(!!b.meta.emotions)-Number(!!a.meta.emotions));
}
function collection(all){
 const catalog=[[],[],[]],art=Object.create(null),owners=new Map();
 for(const p of all.sort((a,b)=>a.meta.order-b.meta.order)){
  const d=p.meta;
  catalog[d.section].push(...d.volumes);Object.assign(art,d.art);
  for(const key of p.index.keys())owners.set(key,p);
 }
 return {meta:{catalog,art,title:'官方剧情'},files:new Map(),json:key=>owners.get(key).json(key)};
}
async function exportAA(p){
 try{
  const name=p.file.name.replace(/\.aap2?$/i,'.slstory');
  const data=await Compiled.compile(p.meta);
  if(window.StoryDevice){await NativeLibrary.save(name,data);return}
  const a=document.createElement('a');a.download=name;a.href=URL.createObjectURL(data);
  a.click();setTimeout(()=>URL.revokeObjectURL(a.href),60000);
  report('已编译 '+name+' · '+data.size+' 字节');
 }catch(e){if(e.name!=='AbortError')report('编译失败 · '+e.message)}
}
function hasExtraMain(){return [...packs.values()].some(p=>p.meta.episodes&&p.meta.kind==='official')}
function home(id=cat){
 castPreview.invalidate();
 token++;stop();customStory=false;selection=null;notice.hidden=true;
 lines=[];steps=[];storyResult=chatResult=chatData=null;
 const parts=[...packs.values()].filter(p=>p.meta.section!==undefined);
 const old=[...packs.values()].filter(p=>p.meta.catalog).at(-1);
 const all=parts.length?collection(parts):old||collection([]);
 mount(all,shared(all));
 library.splice(0,library.length,...all.meta.catalog);
 for(const key of Object.keys(chapterArt))delete chapterArt[key];
 Object.assign(chapterArt,all.meta.art);
 const hero=media(all.meta.hero||'bg/bg_cs_arona2_01.jpg'),brand=media(all.meta.brand||'ui/title.png');
 $('home').classList.toggle('noArt',!hero||!brand);
 if(hero)$('hero').src=hero;else $('hero').removeAttribute('src');
 if(brand)$('brand').src=brand;else $('brand').removeAttribute('src');
 browse(id).catch(e=>error(e.message));
}
function chapters(pack){
 selection=pack;$('homeBack').hidden=false;$('home').classList.add('detail');
 sub.hidden=false;sub.replaceChildren(node('span','',pack.meta.title),castPreview.trigger(pack.meta.title,pack.meta.episodes.map((_,i)=>i),pack));list.replaceChildren();
 pack.meta.episodes.forEach((ep,i)=>list.append(castPreview.story(button((i+1)+'　'+ep.title,()=>startEpisode(pack,i),'tile episode multi-episode'),pack,i)));
 list.scrollTop=0;
}
function showShelf(){
 token++;stop();customStory=false;selection=null;change('shelf');
 notice.hidden=true;books.replaceChildren();
 {
  const parts=[...packs.values()].filter(p=>p.meta.section!==undefined);
  if(parts.length){
   const all=collection(parts);
   card('官方剧情 · '+all.meta.catalog.flat().reduce((total,v)=>total+v.items.length,0)+' 话','进入选集',()=>{if(!importing)openBook(all)});
   const details=node('details','partList'),summary=node('summary','',parts.length+' 个独立剧情文件');
   details.append(summary);books.append(details);
   for(const p of parts){
    const b=button(p.meta.title,()=>{if(!importing)openBook(collection([p]))},'partButton');
    const entry=node('div','bookrow');
    entry.append(b,removeButton(p.file.name,p.meta.title));details.append(entry);
   }
  }
  for(const [name,p] of packs){
  if(p.meta.section!==undefined)continue;
  const d=p.meta,resource=d.kind==='resources';
  const label=resource?'资源目录 · '+p.files.size+' 个文件':d.catalog?'官方合集 · '+d.catalog.flatMap(c=>c).reduce((sum,v)=>sum+v.items.length,0)+' 话':(/\.aap2?$/i.test(name)?name.split('.').pop().toUpperCase():d.kind==='official'?'官方':'二创')+' · '+d.episodes.length+' 话';
  const row=card(label,d.title,()=>{if(!importing)openBook(p)},resource);
  if(/\.aap2?$/i.test(name))row.append(button('编译',()=>exportAA(p),'compile'));
  row.append(removeButton(name,d.title));
  }
 }
}
function removeButton(name,title){
  const remove=button('×',async()=>{
   if(importing)return;
   if(!confirm('从故事库移除「'+title+'」？原文件会保留。'))return;
   try{if(db)await update(name,null);packs.delete(name);report('');showShelf()}catch{report('移除失败，请重试')}
  },'remove');
  remove.title='从故事库移除';remove.setAttribute('aria-label',remove.title);return remove;
}
function card(label,title,open,locked=false){
 const row=node('div','bookrow'),b=button('',open,'bookcard');
 b.disabled=locked;
 b.append(node('small','',label),node('strong','',title),node('span','',locked?'✓':'›'));
 row.append(b);books.append(row);return row;
}
function openBook(p){
 try{
  report('');
  if(!p.meta.catalog){
   const target=p.meta.kind==='fan'?3:0;
   if(view==='shelf'||target!==cat)home(target);
   if(p.meta.episodes.length===1)startEpisode(p,0);else chapters(p);
   return;
  }
  const first=p.meta.catalog.findIndex(c=>c.length);
  home(first);
  if(first===0&&p.meta.catalog[0].length===1&&library[0].length>1){
   const v=p.meta.catalog[0][0];
   if(mainMap.active())$('mainSwitch').click();
   if(v.items.length===1){vol=v;play(v.items[0],$('homeBack'))}else detail(v);
  }
 }catch(e){showShelf();report(e.message)}
}
async function startEpisode(p,i){
 const turn=++token;
 try{
  stop();
  const ep=p.episode?await p.episode(i):p.meta.episodes[i];
  if(turn!==token)return;
  mount(p,shared(p));
  storyResult=storyRows(ep);
  if(!storyResult.length)throw Error('本话没有可播放的台词或选项');
  chatData=null;cat=p.meta.kind==='fan'?3:0;customStory=true;selection=p;episode=[i,'',ep.title];begin();
 }catch(e){showShelf();report(e.message)}
}
function customEnd(box){
 const i=episode[0]+1,p=selection;
 if(p.meta.episodes[i])box.append(button('下一话　'+p.meta.episodes[i].title,()=>startEpisode(p,i),'choice primary'));
 box.append(button('返回选集',leave,'choice'));
}
function update(name,file){
 return new Promise((resolve,reject)=>{
  const tx=db.transaction('books','readwrite'),store=tx.objectStore('books');
  if(file)store.put(file,name);else store.delete(name);
  tx.oncomplete=resolve;tx.onabort=()=>reject(tx.error);
 });
}
async function restore(){
 try{
  const req=indexedDB.open('storylite-content',1);
  req.onupgradeneeded=()=>req.result.createObjectStore('books');
  db=await new Promise((resolve,reject)=>{req.onsuccess=()=>resolve(req.result);req.onerror=reject});
  const saved=db.transaction('books').objectStore('books').getAll();
  const files=await new Promise((resolve,reject)=>{saved.onsuccess=()=>resolve(saved.result);saved.onerror=reject});
  for(const record of files)try{const file=NativeLibrary.restore(record);packs.set(file.entries?'dir/'+file.name:file.name,file.entries?await ResourceTree.open(file):await StoryFormat.open(file))}catch{report('无法恢复 '+record.name+'，请重新导入')}
 }catch{report('本机存储不可用，本次导入仅在当前窗口有效')}
 home(0);
}
$('includeRig').checked=!low;
try{$('includeRig').checked=JSON.parse(localStorage.getItem('sl.rig-import')??String(!low))}catch{}
$('includeRig').onchange=()=>{try{localStorage.setItem('sl.rig-import',JSON.stringify($('includeRig').checked))}catch{}};
const ready=restore();
let importing=false;
async function addBooks(files){
 if(importing)return;
 importing=true;$('import').disabled=$('importFolder').disabled=true;
 await ready;
 const failures=[];
 try{
  const records=ResourceTree.split(files);
  if(!records.length)failures.push('没有找到可导入的剧情或资源目录。');
  const incoming=new Set();
  for(const file of records){
   report('正在读取 '+file.name);
   try{
    if(file.entries&&!$('includeRig').checked)file.entries=file.entries.filter(([key])=>!/^rig\//i.test(key));
    if(file.entries&&!file.entries.length)throw Error('未选中可导入的资源');
    const name=file.entries?'dir/'+file.name:file.name;
    if(incoming.has(name))throw Error('重名，请分开导入或改名');
    incoming.add(name);
    const p=file.entries?await ResourceTree.open(file):await StoryFormat.open(file);
    if(packs.has(name)&&!confirm('替换故事库中的同名文件「'+file.name+'」？'))continue;
    if(p.meta.section!==undefined){
     const conflict=[...packs].find(([k,q])=>k!==name&&q.meta.section===p.meta.section&&q.meta.order===p.meta.order);
     if(conflict)throw Error('相同分卷已存在，请先移除 '+conflict[0]);
    }
    packs.set(name,p);
    try{if(!db)throw Error();await update(name,NativeLibrary.persist(file))}catch(error){failures.push(file.name+' 本次可用，无法持久保存 · '+error.message)}
   }catch(e){failures.push(file.name+' · '+e.message)}
  }
  showShelf();if(!failures.length&&![...packs.values()].some(p=>p.meta.catalog||p.meta.kind==='resources')&&files.some(f=>/\.aap2?$/i.test(f.name)))failures.push('尚未导入资源包，AA 故事将以文字模式播放。');
  report(failures.join('\n'));
 }finally{importing=false;$('import').disabled=$('importFolder').disabled=false}
}
$('import').onclick=()=>window.StoryDevice?StoryDevice.pick(false):$('files').click();
$('importFolder').onclick=()=>window.StoryDevice?StoryDevice.pick(true):$('folder').click();
$('folder').onchange=$('files').onchange=e=>{addBooks([...e.target.files]);e.target.value=''};
$('closeShelf').onclick=()=>{if(!importing)home(cat)};
$('toShelf').onclick=()=>{report('');showShelf()};
document.addEventListener('dragover',e=>e.preventDefault());
document.addEventListener('drop',async e=>{
 e.preventDefault();
 if(!['home','shelf'].includes(view)||theatre.settings.open||castPreview.dialog.open||importing)return;
 if(view!=='shelf')showShelf();
 const entries=[...e.dataTransfer.items].map(i=>i.webkitGetAsEntry?.()).filter(Boolean);
 try{
  if(entries.some(e=>e.isDirectory)){report('正在扫描资源目录…');await addBooks(await ResourceTree.drop(entries))}
  else await addBooks([...e.dataTransfer.files]);
 }catch(err){report(err.message)}
});
document.addEventListener('keydown',e=>{
 if(view==='shelf'&&e.key==='Escape'&&!theatre.settings.open&&!importing)home(cat);
});
