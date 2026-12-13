'use strict';
const packs=new Map(),books=$('books'),statusLine=$('status');
let selection=null,db;
function report(s){statusLine.textContent=s}
function showShelf(pack=null){
 token++;stop();customStory=false;selection=pack;cat=0;
 change('shelf');clearMedia();currentPack=null;
 lines=[];steps=[];storyResult=chatResult=chatData=null;library.length=0;
 notice.hidden=true;
 $('shelfTitle').textContent=pack?pack.meta.title:'故事库';
 $('drop').hidden=!!packs.size;
 books.replaceChildren();
 if(pack){
  books.append(button('‹　返回故事库',()=>showShelf(),'return'));
  pack.meta.episodes.forEach((ep,i)=>card('第 '+(i+1)+' 话',ep.title,()=>startEpisode(pack,i)));
 }else for(const [name,p] of packs){
  const d=p.meta,resource=d.kind==='resources';
  const label=resource?'资源包 · 已启用':d.catalog?'官方合集 · '+d.catalog.flatMap(c=>c).reduce((sum,v)=>sum+v.items.length,0)+' 话':(/\.aap2?$/i.test(name)?name.split('.').pop().toUpperCase():d.kind==='official'?'官方':'二创')+' · '+d.episodes.length+' 话';
  const row=card(label,d.title,()=>{if(!importing)openBook(p)},resource);
  const remove=button('×',async()=>{
   if(importing)return;
   if(!confirm('从故事库移除「'+d.title+'」？原文件会保留。'))return;
   try{if(db)await update(name,null);packs.delete(name);report('');showShelf()}catch{report('移除失败，请重试')}
  },'remove');
  remove.title='从故事库移除';remove.setAttribute('aria-label',remove.title);row.append(remove);
 }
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
   if(p.meta.episodes.length===1)startEpisode(p,0);
   else showShelf(p);
   return;
  }
  mount(p);
  library.splice(0,library.length,...p.meta.catalog);
  for(const key of Object.keys(chapterArt))delete chapterArt[key];
  Object.assign(chapterArt,p.meta.art);
  $('hero').src=media(p.meta.hero||'bg/bg_cs_arona2_01.jpg');
  $('brand').src=media(p.meta.brand||'ui/title.png');
  browse(0).catch(e=>{showShelf();report(e.message)});
 }catch(e){showShelf();report(e.message)}
}
function startEpisode(p,i){
 try{
  stop();mount(p,[...packs.values()].filter(v=>v!==p&&(v.meta.catalog||v.meta.kind==='resources')));
  const ep=p.meta.episodes[i];
  storyResult=storyRows(ep);
  if(!storyResult.length)throw Error('本话没有可播放的台词或选项');
  chatData=null;cat=0;customStory=true;selection=p;episode=[i,'',ep.title];begin();
 }catch(e){showShelf();report(e.message)}
}
function customEnd(box){
 const i=episode[0]+1,p=selection;
 if(p.meta.episodes[i])box.append(button('下一话　'+p.meta.episodes[i].title,()=>startEpisode(p,i),'choice primary'));
 box.append(button('返回故事库',()=>showShelf(p.meta.episodes.length>1?p:null),'choice'));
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
  for(const file of files)try{packs.set(file.name,await StoryFormat.open(file))}catch{report('无法恢复 '+file.name+'，请重新导入')}
 }catch{report('本机存储不可用，本次导入仅在当前窗口有效')}
 showShelf();
}
const ready=restore();
let importing=false;
async function addBooks(files){
 if(importing)return;
 importing=true;
 await ready;
 const failures=[];
 try{
  for(const file of files){
   report('正在读取 '+file.name);
   try{
    const p=await StoryFormat.open(file);
    if(packs.has(file.name)&&!confirm('替换故事库中的同名文件「'+file.name+'」？'))continue;
    packs.set(file.name,p);
    try{if(!db)throw Error();await update(file.name,file)}catch{failures.push(file.name+' 仅本次可用，请检查存储空间')}
   }catch(e){failures.push(file.name+' · '+e.message)}
  }
  showShelf();if(!failures.length&&![...packs.values()].some(p=>p.meta.catalog||p.meta.kind==='resources')&&files.some(f=>/\.aap2?$/i.test(f.name)))failures.push('尚未导入资源包，AA 故事将以文字模式播放。');
  report(failures.join('\n'));
 }finally{importing=false}
}
$('drop').onclick=$('import').onclick=()=>$('files').click();
$('files').onchange=e=>{addBooks([...e.target.files]);e.target.value=''};
$('preferences').onclick=()=>$('homeSettings').click();
$('toShelf').onclick=()=>showShelf();
document.addEventListener('dragover',e=>e.preventDefault());
document.addEventListener('drop',e=>{
 e.preventDefault();
 if(view==='shelf'&&!theatre.settings.open)addBooks([...e.dataTransfer.files]);
});
document.addEventListener('keydown',e=>{
 if(view==='shelf'&&selection&&e.key==='Escape'&&!theatre.settings.open)showShelf();
});
