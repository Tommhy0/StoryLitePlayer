'use strict';
const {test}=require('node:test');
const assert=require('node:assert/strict');
const fs=require('node:fs');
const path=require('node:path');
const names=require('../web/memorial-names.js');
const folders=require('../web/memorial-folders.js');
global.window=global;
global.MemorialFolders=folders;
global.StoryLiteMemorial={list:async()=>[]};
global.sources=new Map();
require('../web/memorial-index.js');
require('../web/memorial-sources.js');
const file=(relativeName,body='x')=>Object.assign(new Blob([body]),{relativeName,native:true,record:{path:relativeName}});
const model=stem=>[file('assets/'+stem+'.skel'),file('assets/'+stem+'.atlas',stem+'.png\n'),file('assets/'+stem+'.png')];
const row=sc=>[sc.title,sc.descriptor.title,sc.descriptor.speaker,sc.fullName];
const index=catalog=>MemorialIndex.parse({version:1,catalog});

test('Web and native use the same sorted, unique, exact model labels',()=>{
 const src=fs.readFileSync(path.join(__dirname,'../native/core/memorial_names.h'),'utf8');
 const native=Array.from(src.matchAll(/^\s*\{(".*")\},$/gm),m=>JSON.parse('['+m[1]+']'));
 const web=Object.entries(names).map(([key,v])=>[key,v.title,v.speaker,v.fullName]);
 assert.deepEqual(native,web);
 const keys=Object.keys(names);
 assert.ok(keys.length>=288);
 assert.deepEqual(keys,[...keys].sort());
 assert.ok(keys.every(k=>k===k.toLowerCase()&&names[k].title!==k&&names[k].speaker));
});

test('clean install has no entries until models are mounted and preserves outfit identity',async()=>{
 assert.equal(MemorialIndex.info,null);
 assert.deepEqual(await MemorySources.list(),[]);
 const models=['CH0063_Home','Hina_home','SHIROKO_ridingsuit_home','CH0263_home','ch0063_home_teen'];
 const files=models.flatMap(model);
 files.push(file('Characters.json',JSON.stringify({characters:[{id:'ch0063_home',name:'히나(수영복)'}]})));
 await MemorySources.attach(files.reverse(),{only:true});
 const read=async stem=>row(await MemorySources.find(stem));
 assert.deepEqual(await read('ch0063_home'),['日奈（泳装）','日奈（泳装）','日奈','空崎日奈']);
 assert.equal((await read('hina_home'))[0],'日奈');
 assert.equal((await read('ch0063_home_teen'))[0],'ch0063_home_teen');
 const old=index({Shiroko_RidingSuit_home:{title:'白子＊恐怖（骑行）',speaker:'白子＊恐怖',bgm:39},
   CH0263_home:{title:'ch0263_HOME'},CH0063_home:{title:' ',speaker:'CH0063_home'}});
 MemorialIndex.apply(old);await MemorySources.rescan();
 assert.deepEqual(await read('shiroko_ridingsuit_home'),['白子（骑行服）','白子（骑行服）','白子','砂狼白子']);
 assert.equal((await read('ch0263_home'))[0],'白子＊恐怖');
 assert.equal((await read('ch0063_home'))[2],'日奈');
 assert.equal(old.catalog.shiroko_ridingsuit_home.bgm,39);
 await MemorySources.detach();MemorialIndex.apply(null);
});

test('custom labels survive selection order and restoration, removing them restores defaults',async()=>{
 const files=model('CH0063_home');
 const custom=index({ch0063_HOME:{title:'自选（夏季）',fullName:'自选姓名',offset:.4}});
 for(const first of [true,false]){
  MemorialIndex.apply(first?custom:null);
  await MemorySources.attach(files,{only:true});
  if(!first){MemorialIndex.apply(MemorialIndex.parse(structuredClone(custom)));await MemorySources.rescan()}
  const sc=await MemorySources.find('CH0063_home');
  assert.deepEqual(row(sc),['自选（夏季）','自选（夏季）','自选','自选姓名']);
  assert.equal(sc.descriptor.stage.focus[0],.4*3012);
  MemorialIndex.apply(index({ch0063_home:{speaker:'指定署名'}}));await MemorySources.rescan();
  assert.equal((await MemorySources.find('CH0063_home')).descriptor.speaker,'指定署名');
  MemorialIndex.apply(null);await MemorySources.rescan();
  assert.equal((await MemorySources.find('CH0063_home')).title,'日奈（泳装）');
  await MemorySources.detach();
 }
});

test('new models accept unambiguous Viewer and Fish labels without relying on file order',async()=>{
 const viewer=file('Characters.json',JSON.stringify({characters:[
  {id:'guest_HOME',name:'Guest'},{id:'extra_home',name:'新同学(便装)'},
  {id:'duo_home',name:'甲'},{id:'DUO_home',name:'乙'}
 ]}));
 const fish=file('src/locales/zh-CN.yaml',[
  'memorialLobbies:',"  - name: '访客（参观）'","  - name: 混合",
  'memorialLobbies[1]:','  voice:','    Duo_MemorialLobby_1: x','    Other_MemorialLobby_2: y',
  'memorialLobbies[0]:','  voice:','    GUEST_MemorialLobby_2: 正确'
 ].join('\n'));
 const input=['Extra_home','Guest_home','Duo_home','Other_home'].flatMap(model);
 await MemorySources.attach([viewer],{only:true});
 await MemorySources.attach(input,{only:true});
 assert.equal((await MemorySources.find('guest_home')).title,'Guest');
 await MemorySources.attach([fish],{only:true});
 const get=key=>MemorySources.find(key+'_home');
 assert.equal((await get('guest')).title,'访客（参观）');
 assert.equal((await get('guest')).descriptor.subtitles.guest_memoriallobby_2,'正确');
 assert.equal((await get('extra')).descriptor.speaker,'新同学');
 assert.equal((await get('duo')).title,'Duo_home');
 assert.equal((await get('other')).title,'Other_home');
 assert.ok(MemorySources.nativeLinks().includes(viewer.record));
 await MemorySources.detach();
});
