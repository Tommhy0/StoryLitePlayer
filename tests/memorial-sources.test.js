'use strict';
const test=require('node:test');
const assert=require('node:assert/strict');
const folders=require('../web/memorial-folders.js');
function library(){
 global.window=global;
 global.MemorialFolders=folders;
 global.MemorialCatalog={sample_home:{bgm:21}};
 global.StoryLiteMemorial={list:async()=>[]};
 global.sources=new Map();
 delete require.cache[require.resolve('../web/memorial-sources.js')];
 require('../web/memorial-sources.js');
 return window.MemorySources;
}
const file=(relativeName,body='x')=>Object.assign(new Blob([body]),{relativeName,native:true,record:{path:relativeName}});
const model=(folder,stem='Sample_home',data='s')=>[
 file(folder+stem+'.skel',data),file(folder+stem+'.atlas','page.png\nsize:1,1\n'),file(folder+'page.png',data)];
const read=async (sc,path)=>new TextDecoder().decode(await sc.read(path));
const key='sample_memoriallobby_1_1';
test('default mount picks one viewer skeleton per model, keeps sidecars and respects explicit selections',async()=>{
 const lib=library();await lib.attach([
  ...model('viewer/assets/','Sample_home','viewer'),...model('fish/l2d/sample/','sample_HOME','fish'),
  file('viewer/audio/sample/'+key+'.ogg','ja'),file('fish/l2d/sample/zh-CN/'+key+'.mp3','zh'),
  file('fish/l2d/sample/Theme_21.mp3','music'),file('fish/zh-CN.yaml','voice:\n  '+key+': sample')]);
 await lib.rescan();
 assert.equal(lib.available().length,1);assert.deepEqual(lib.issues,[]);
 const sc=await lib.find('Sample_Home');
 assert.equal(sc.source,'viewer');assert.equal(await read(sc,sc.descriptor.model.entry),'viewer');
 assert.equal(await read(sc,sc.descriptor.voices[key].ja),'ja');
 assert.equal(await read(sc,sc.descriptor.voices[key].zh),'zh');
 assert.equal(sc.descriptor.subtitles[key],'sample');
 assert.equal(await read(sc,sc.descriptor.music.path),'music');
 await lib.attach([...model('viewer/assets/','Sample_home','picked'),file('viewer/assets/ja-JP/'+key+'.ogg','preferred')],{only:true});
 await lib.rescan();
 const manual=await lib.find('sample_home');
 assert.equal((await lib.list()).length,1);assert.deepEqual(lib.issues,[]);
 assert.equal(await read(manual,manual.descriptor.model.entry),'picked');
 assert.equal(await read(manual,manual.descriptor.voices[key].ja),'preferred');
 assert.equal(await read(manual,manual.descriptor.voices[key].zh),'zh');
 await lib.detach();
 assert.deepEqual(lib.nativeLinks(),[]);
 assert.equal(await lib.find('sample_home'),undefined);
});
test('a dedicated directory import ignores stories, cache files, excluded models and unrelated textures',async()=>{
 const pack=[file('Official/custom/memorial.json'),file('Official/custom/custom_home.skel')];
 const wanted=[...model('assets/'),file('audio/sample/'+key+'.ogg'),file('zh-CN.yaml','voice:\n  '+key+': line')];
 const unwanted=[file('story.slstory'),file('assets/Screenshot.png'),file('assets/icons/photo.png'),file('assets/menu.ogg'),
  file('resources.json'),...model('_excluded_multi/','LobbyDemo_multi'),...model('node_modules/bad/','Test_home')];
 const lib=library(),result=await lib.attach([...pack,...wanted,...unwanted],{only:true});
 assert.deepEqual(result.remaining,pack);assert.equal(result.handled,true);assert.equal(lib.available().length,1);
 assert.deepEqual(lib.nativeLinks().map(v=>v.path).sort(),wanted.map(f=>f.record.path).sort());
 const others=await lib.attach(unwanted,{only:true});
 assert.deepEqual(others,{handled:false,remaining:[]});
 assert.equal(lib.available().length,1);
 const normal=await lib.attach([unwanted[0],...wanted]);
 assert.equal(normal.remaining[0].relativeName,'story.slstory');
});
test('Mashiro variant resolves actual CH0061 event owner without any duplicated files',async()=>{
 const lib=library(),id='ch0061_memoriallobby_2_1';
 const extra=[file('audio/ch0061/'+id+'.ogg','ja'),file('_CN/ch0061/'+id+'.ogg','zh'),
   file('zh-CN.yml','voice:\n  '+id+': sentence')];
 assert.equal((await lib.attach(extra,{only:true})).handled,true);
 await lib.attach([...model('assets/','Mashiro_swimsuit_home'),...model('base/','Mashiro_home')],{only:true});
 const sc=await lib.find('Mashiro_swimsuit_home'),base=await lib.find('Mashiro_home');
 assert.equal(await read(sc,sc.descriptor.voices[id].zh),'zh');
 assert.equal(await read(sc,sc.descriptor.voices[id].ja),'ja');
 assert.equal(sc.descriptor.subtitles[id],'sentence');
 assert.deepEqual(base.descriptor.voices,{});assert.deepEqual(base.descriptor.subtitles,{});
 assert.equal(lib.nativeLinks().length,9);
});
test('a subtitle-only supplement can replace an earlier label without changing the matching audio',async()=>{
 const lib=library();await lib.attach([...model('viewer/assets/'),file('viewer/zh-CN.yaml','voice:\n  '+key+': old'),
   file('viewer/audio/sample/'+key+'.ogg','voice')]);
 await lib.rescan();
 const sub=file('viewer/zh-CN.yaml','voice:\n  '+key+': new');
 await lib.attach([sub],{only:true});
 const sc=await lib.find('sample_home');
 assert.equal(sc.descriptor.subtitles[key],'new');
 assert.equal(await read(sc,sc.descriptor.voices[key].ja),'voice');
 assert.ok(lib.nativeLinks().includes(sub.record));
});
