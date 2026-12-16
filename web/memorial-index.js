'use strict';
// Optional data-only sidecar. Localized display names do not create scenes or cues.
window.BondCueShape=function(rows){
 let h=2166136261;
 const add=n=>{h=Math.imul(h^n,16777619)};
 function visit(items){
  add(items.length);
  for(const row of items){
   add(row[0].charCodeAt(0));add(row[1].length);
   if(row[0]==='q')for(const option of row[1]){add(option[0].length);visit(option[1])}
  }
 }
 visit(rows);return h>>>0;
};
window.MemorialIndex=(()=>{
 const fileName='memorial-index.json';
 const check=ok=>{if(!ok)throw Error('记忆大厅索引格式错误，请检查版本、模型编号与演出时间。')};
 const object=v=>v!==null&&typeof v==='object'&&!Array.isArray(v);
 const int=(n,max=0xffffffff)=>Number.isInteger(n)&&n>=0&&n<=max;
 const stem=k=>typeof k==='string'&&/^[a-z0-9][a-z0-9_-]{0,95}$/i.test(k);
 const action=v=>typeof v==='string'&&/^(Idle_\d+|Talk_\d+_[MA])(_CN)?$/i.test(v);
 const text=s=>typeof s==='string'&&s.length<=150&&!/[\0-\x1f]/.test(s);
 function table(data,valid,read){
  check(object(data));
  const result=Object.create(null);
  for(const [key,row] of Object.entries(data)){
   check(valid(key));result[key.toLowerCase()]=read(row);
  }
  return result;
 }
 function episode(d){
  check(object(d)&&stem(d.key)&&int(d.character)&&int(d.schedule)&&int(d.length,100000)&&d.length>0&&int(d.shape));
  const path=k=>(typeof k==='string'||int(k))&&String(k).length<=128&&/^\d+(\/\d+\/\d+)*$/.test(k)&&Number(String(k).split('/')[0])<d.length;
  const row={key:d.key,character:d.character,schedule:d.schedule,length:d.length,shape:d.shape};
  for(const field of ['group','music','lead','musicDelay']){
   if(d[field]==null)continue;
   check(int(d[field],field==='lead'||field==='musicDelay'?120000:0xffffffff));row[field]=d[field];
  }
  check(Array.isArray(d.cues)&&d.cues.length<=4096);
  row.cues=d.cues.map(pair=>{
   check(Array.isArray(pair)&&pair.length===2);
   const [at,clip]=pair;
   check(clip===null?int(at,d.length):path(at)&&action(clip));
   return [at,clip];
  });
  if(d.timing)row.timing=table(d.timing,path,n=>{check(int(n,120000));return n});
  if(d.join){check(Array.isArray(d.join)&&d.join.every(path));row.join=d.join.slice()}
  if(d.repairs){
   check(Array.isArray(d.repairs)&&d.repairs.length<=1024);
   row.repairs=d.repairs.map(r=>{
    check(Array.isArray(r)&&r.length===4);
    const [a,b,clip,ms]=r;
    check(int(a,d.length-1)&&int(b,d.length)&&a<=b&&action(clip)&&int(ms,120000)&&ms>0);
    return [a,b,clip,ms];
   });
  }
  if(d.silent){
   const {at,events}=d.silent;
   check(int(at,d.length)&&Array.isArray(events)&&events.length>=2&&events.length<=1024);
   row.silent={at,events:events.map((r,i)=>{
    check(Array.isArray(r)&&r.length===2&&int(r[0],3600000)&&(i?r[0]>events[i-1][0]:r[0]===0));
    check(i===events.length-1?r[1]===null:action(r[1]));return r.slice();
   })};
  }
  check(row.silent||row.cues.length>0&&row.cues.at(-1)[1]===null);
  return row;
 }
 function parse(input){
  check(object(input)&&input.version===1);
  const catalog=table(input.catalog??{},stem,d=>{
   check(object(d));
   const row={};
   for(const key of ['title','speaker','fullName'])if(d[key]!=null){check(text(d[key]));row[key]=d[key].trim()}
   for(const key of ['character','bgm'])if(d[key]!=null){check(int(d[key]));row[key]=d[key]}
   if(d.offset!=null){check(Number.isFinite(d.offset)&&d.offset>=0&&d.offset<=1);row.offset=d.offset}
   check(Object.keys(row).length);
   return row;
  });
  const focus=table(input.focus??{},stem,n=>{check(Number.isFinite(n)&&n>=0&&n<=3012);return n});
  const episodes=table(input.episodes??{},k=>/^\d{1,12}$/.test(k),episode);
  check(Object.keys(catalog).length||Object.keys(episodes).length||Object.keys(focus).length);
  return {version:1,catalog,focus,episodes};
 }
 async function read(file){
  if(!file.size||file.size>2*1024*1024)throw Error('记忆大厅索引为空或超过 2 MiB');
  return parse(JSON.parse((await file.text()).replace(/^\uFEFF/,'')));
 }
 let info=null;
 function apply(data){
  window.MemorialCatalog=data?.catalog??Object.create(null);
  window.MemorialFocus=data?.focus??Object.create(null);
  window.BondCues=data?.episodes??Object.create(null);
  info=data?{models:Object.keys(data.catalog).length,episodes:Object.keys(data.episodes).length}:null;
 }
 apply(null);
 return Object.freeze({fileName,parse,read,apply,get info(){return info}});
})();
