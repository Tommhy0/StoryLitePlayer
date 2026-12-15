'use strict';
const castPreview=(()=>{
 const dialog=document.getElementById('castDialog'),npc=document.getElementById('castNPC');
 const body=document.getElementById('castBody'),status=document.getElementById('castStatus');
 const groups=[['student','学生'],['satellite','卫星角色'],['other','其他角色'],['npc','NPC']];
 let cache=new WeakMap();
 let job=null;
 try{npc.checked=localStorage.getItem('sl.cast.npc')==='1'}catch{}
 npc.onchange=()=>{
  try{localStorage.setItem('sl.cast.npc',npc.checked?'1':'0')}catch{}
  if(job)paint(job);
 };
 dialog.querySelector('button').onclick=()=>dialog.close();
 dialog.onclick=e=>{
  if(e.target!==dialog)return;
  const r=dialog.getBoundingClientRect();
  if(e.clientX<r.left||e.clientX>r.right||e.clientY<r.top||e.clientY>r.bottom)dialog.close();
 };
 dialog.onclose=()=>{if(!dialog.open){job=null;body.replaceChildren()}};
 function paint(state){
  const {members,total,done,failed}=state;
  const fragment=document.createDocumentFragment();
  let count=0;
  for(const [group,title] of groups){
   if(group==='npc'&&!npc.checked)continue;
   const entries=[...members.values()].filter(p=>p.kind===group);
   if(!entries.length)continue;
   count+=entries.length;
   const section=node('section'),heading=node('h3','',title),grid=node('ul');
   heading.append(node('small','',String(entries.length)));
   for(const p of entries){
    const item=node('li'),face=node('span','cast-face',Array.from(p.name)[0]);
    if(p.icon){
     const src=media('momo/'+p.icon+'.webp');
     if(src){
      const pic=node('img');pic.alt='';pic.loading='lazy';pic.decoding='async';
      pic.onerror=()=>pic.remove();pic.src=src;face.append(pic);
     }
    }
    item.append(face,node('b','',p.name));
    if(total>1)item.append(node('small','',p.count+' 话'));
    grid.append(item);
   }
   section.append(heading,grid);fragment.append(section);
  }
  if(!count&&done===total)fragment.append(node('p','cast-empty',failed===total?'无法读取，请检查剧情文件':members.size?'已隐藏 NPC，可开启上方开关查看':'没有可识别的出场角色'));
  body.replaceChildren(fragment);
  status.textContent=done<total?'正在读取 '+done+' / '+total+' 话':
   (failed?failed+' 话读取失败 · ':'')+'显示 '+count+' 人'+(total>1?' · 共 '+total+' 话':'');
 }
 async function show(title,pack,parts,contact){
  const state=job={members:new Map(),total:parts.length,done:0,failed:0};
  document.getElementById('castScope').textContent=title;
  body.replaceChildren();body.scrollTop=0;
  status.textContent='正在读取…';dialog.showModal();
  const custom=!!pack.meta.episodes;
  const dir=CastIndex.directory([...shared(pack),pack],library[1]);
  if(!cache.has(pack))cache.set(pack,new Map());
  const saved=cache.get(pack);
  let last=performance.now();
  for(const part of parts){
   if(job!==state||!dialog.open)return;
   const key=custom?part:part[0];
   try{
    let people=saved.get(key);
    if(!people){
     const index=CastIndex.collector(dir,custom);
     if(custom)index.episode(pack.episode?await pack.episode(part):pack.meta.episodes[part]);
     else{
      if(contact)index.add(contact,'','student');
      index.rows(await pack.json('story/'+key+'.json'));
     }
     people=index.values();
     if(saved.size>=192)saved.delete(saved.keys().next().value);
     saved.set(key,people);
    }
    for(const p of people){
     const entry=state.members.get(p.name);
     if(entry)entry.count++;
     else state.members.set(p.name,{...p,count:1});
    }
   }catch{state.failed++}
   state.done++;
   if(performance.now()-last>20){
    if(job!==state||!dialog.open)return;
    status.textContent='正在读取 '+state.done+' / '+state.total+' 话';
    await new Promise(resolve=>setTimeout(resolve,0));last=performance.now();
   }
  }
  if(job===state&&dialog.open)paint(state);
 }
 function trigger(title,parts,pack=currentPack,contact=''){
  const b=button('',()=>show(title,pack,parts,contact),'cast-trigger');
  b.innerHTML=icon('people');b.title='预览出场角色';
  b.setAttribute('aria-label','预览出场角色 · '+title);
  b.setAttribute('aria-haspopup','dialog');
  return b;
 }
 function row(main,...args){
  const wrap=node('div','cast-row');
  wrap.append(main,trigger(...args));return wrap;
 }
 function story(main,pack,index){
  const ep=pack.meta.episodes;
  return row(main,index==null?pack.meta.title:ep[index].title,index==null?ep.map((_,i)=>i):[index],pack);
 }
 // Reimports can replace the same resource names with different identities.
 return {row,story,trigger,dialog,invalidate(){cache=new WeakMap()}};
})();
