'use strict';
const test=require('node:test');
const assert=require('node:assert/strict');
const {scan}=require('../web/memorial-folders.js');

// Synthetic names, one-byte placeholders and tiny text indexes only.
const file=(relativeName,content='x')=>Object.assign(new Blob([content]),{relativeName});
const model=(folder='',stem='Sample_home',value='x')=>[
 file(folder+stem+'.skel',value),file(folder+stem+'.atlas','page.png\nsize: 1,1'),file(folder+'page.png',value)
];
const read=async(s,p)=>new TextDecoder().decode(await s.read(p));
const key='sample_memoriallobby_1_2';
const lookup={sample_home:{title:'样例',bgm:21,offset:.68}};
test('plain files, webkit paths and native references preserve their original bytes until read',async()=>{
 const reads=[];
 function ref(path,content){
  return {relativeName:path,webkitRelativePath:'ignore/'+path,name:'ignore',size:content.length,
   async text(){reads.push('text '+path);return content},
   async arrayBuffer(){reads.push('bytes '+path);return new TextEncoder().encode(content).buffer}};
 }
 const base='资料/public/l2d/demo/';
 const files=[
  ref(base+'Sample_home.Skel','s'),
  ref(base+'sample_HOME.atlas.txt','\uFEFF\r\nfirst_CN.png\r\nsize: 1,1\r\nsprite.png\r\n  bounds: 0,0,1,1\r\n\r\n./tex/second.webp\r\nsize: 1,1'),
  ref(base+'first_CN.PNG','a'),ref(base+'tex/second.webp','b'),
  ref(base+'ja-JP/Sample_MemorialLobby_1_2.mp3','j'),ref(base+'zh-CN/'+key+'.ogg','z'),
  ref(base+'Theme_21.mp3','m'),ref('music/21.ogg','o'),
  ref('资料/src/locales/zh-CN.yaml','memorialLobbies[0]:\n  voice:\n    Sample_MemorialLobby_1_2: 测试 # 注释'),
  ref('资料/other.yaml','ignored'),ref('资料/public/l2d/demo/other.json','ignored')
 ];
 const {scenes,issues}=await scan(files,lookup);
 assert.deepEqual(issues,[]);
 assert.deepEqual(reads,['text 资料/src/locales/zh-CN.yaml','text '+base+'sample_HOME.atlas.txt']);
 assert.equal(scenes.length,1);
 const s=scenes[0],d=s.descriptor;
 assert.equal(s.source,'fish');assert.equal(s.stem,'Sample_home');
 assert.equal(s.folder,base.slice(0,-1));assert.equal(s.cnPages,true);assert.equal(s.pageCount,2);
 assert.equal(d.version,1);assert.equal(d.id,s.id);assert.equal(d.title,'样例');
 assert.equal(d.speaker,'样例');assert.equal(d.interactive,true);
 assert.deepEqual(d.stage,{width:3012,height:1694.25,origin:[1506,1694.25],focus:[.68*3012,800]});
 assert.deepEqual(d.model,{kind:'spine',entry:base+'Sample_home.Skel',atlas:base+'sample_HOME.atlas.txt'});
 assert.deepEqual(d.music,{path:base+'Theme_21.mp3',volume:1});
 assert.deepEqual(d.subtitles,{[key]:'测试'});
 assert.equal(await read(s,d.model.entry),'s');
 assert.equal(await read(s,base+'first_CN.png'),'a');
 assert.equal(await read(s,base+'tex/second.webp'),'b');
 assert.equal(await read(s,d.voices[key].ja),'j');
 assert.equal(await read(s,d.voices[key].zh),'z');
 assert.equal(await read(s,d.music.path),'m');
 await assert.rejects(s.read('music/21.ogg'));await assert.rejects(s.read('资料/other.yaml'));
 const flat=await scan(model().map(f=>Object.assign(f,{name:f.relativeName,relativeName:''})));
 assert.equal(flat.scenes[0].source,'local');
 assert.equal(flat.scenes[0].descriptor.music,undefined);
 const webkit=await scan(model('Root\\').map(f=>Object.assign(f,{webkitRelativePath:f.relativeName,relativeName:''})));
 assert.equal(webkit.scenes[0].descriptor.model.entry,'Root/Sample_home.skel');
});

test('duplicate model names stay separate and exact event keys can fill absent languages',async()=>{
 const files=[
  ...model('first/assets/','Sample_home','a'),...model('other/l2d/v/','sample_HOME','b'),
  file('first/audio/sample/'+key+'.ogg','j'),file('first/audio/_CN/sample/'+key+'.ogg','z'),
  file('first/audio/_KR/sample/'+key+'.ogg','k'),file('first/audio/foreign/foreign_memoriallobby_1_2.ogg'),
  file('other/l2d/v/ja-JP/'+key+'.mp3','J'),file('other/l2d/v/zh-CN/'+key+'.mp3','Z'),
  file('other/l2d/v/Theme_21.mp3','M'),file('music/21.ogg','m'),
  file('other/zh-CN.yaml','voice:\n  '+key+': "行\\n二"')
 ];
 const {scenes,issues}=await scan(files,lookup);
 assert.equal(scenes.length,2);assert.match(issues.join('\n'),/2 个来源/);
 assert.equal(new Set(scenes.map(s=>s.id)).size,2);
 assert.deepEqual((await scan([...files].reverse(),lookup)).scenes.map(s=>s.id),scenes.map(s=>s.id));
 for(const [i,s] of scenes.entries()){
  const d=s.descriptor;
  assert.equal(s.source,['viewer','fish'][i]);
  assert.equal(await read(s,d.model.entry),'ab'[i]);
  assert.equal(await read(s,s.folder+'/page.png'),'ab'[i]);
  await assert.rejects(s.read(scenes[1-i].folder+'/page.png'));
  await assert.rejects(s.read(scenes[1-i].descriptor.model.entry));
  assert.deepEqual(Object.keys(d.voices),[key]);
  assert.equal(await read(s,d.voices[key].ja),'jJ'[i]);
  assert.equal(await read(s,d.voices[key].zh),'zZ'[i]);
  assert.equal(await read(s,d.voices[key].ko),'k');
  assert.equal(await read(s,d.music.path),'mM'[i]);
  assert.equal(d.subtitles[key],'行\n二');
 }
});

test('only direct single-line MemorialLobby scalars inside a voice mapping become subtitles',async()=>{
 const yaml=[
  'Sample_MemorialLobby_0: ignored','voice:','  Sample_MemorialLobby_1: plain: text # comment',
  '  Sample_MemorialLobby_2: "two # ok" # comment',"  Sample_MemorialLobby_3: 'it''s fine'",
  '  Sample_MemorialLobby_4: !!js/function "bad"','  Sample_MemorialLobby_5: *ref',
  '  Sample_MemorialLobby_6: &ref bad','  Sample_MemorialLobby_7: [ignored]',
  '  __proto__: bad','  Talk_0: ignored','  nested:','    Sample_MemorialLobby_8: ignored',
  'else:','  Sample_MemorialLobby_9: ignored','lobby[1]:','  voice: # comment',
  '    Other_MemorialLobby_1: ignored','    Sample_MemorialLobby_10: ten'
 ].join('\r\n');
 const {scenes}=await scan([...model(),file('zh-CN.yaml',yaml)]);
 const d=scenes[0].descriptor;
 assert.deepEqual(d.voices,{});
 assert.deepEqual(d.subtitles,{sample_memoriallobby_1:'plain: text',sample_memoriallobby_2:'two # ok',
  sample_memoriallobby_3:"it's fine",sample_memoriallobby_10:'ten'});
});

test('home, teen and lobby multi variants work without manifests and leave existing packs alone',async()=>{
 const files=[...model('a/','Pack_home_Teen'),...model('b/','LobbyPack_multi'),...model('c/','Pack_spr'),
  ...model('d/','Pack_scene'),...model('e/','Pack_multi'),...model('f/','Pack_spr_home'),
  ...model('g/sub/','Pack_home'),file('g/MEMORIAL.JSON'),...model('h/'),file('h/memorial.json'),
  file('b/Theme_4.mp3'),file('a/ja-JP/Talk_01.ogg'),file('a/ja-JP/NormalStory.ogg')];
 const {scenes,issues}=await scan(files);
 assert.deepEqual(issues,[]);
 assert.deepEqual(scenes.map(s=>s.stem),['Pack_home_Teen','LobbyPack_multi']);
 assert.deepEqual(scenes[0].descriptor.stage.focus,[1506,800]);
 assert.deepEqual(scenes[0].descriptor.voices,{talk_01:{ja:'a/ja-JP/Talk_01.ogg'}});
 assert.equal(scenes[1].descriptor.music.path,'b/Theme_4.mp3');
 assert.deepEqual(await scan([...model(),file('memorial.json')]),{scenes:[],issues:[]});
});

test('reject unsafe input and page names, missing and ambiguous files without borrowing a sibling texture',async()=>{
 const bad=['../p.png','..\\p.png','C:/p.png','/p.png','//host/p.png','https://host/p.png','%2e%2e/p.png','data:x.png','t/./p.png'];
 const files=[...model('ok/'),...model('missing/').slice(0,2),file('alone/Test_home.skel'),
  ...model('mixed/'),file('mixed/Page.png'),...model('amb/'),file('amb/SAMPLE_home.SKEL'),
  file('empty/B_home.skel'),file('empty/B_home.atlas','\n \n'),...bad.map(p=>file(p))];
 for(const [i,p] of bad.entries())files.push(file(i+'/T_home.skel'),file(i+'/T_home.atlas',p));
 const {scenes,issues}=await scan(files);
 assert.equal(scenes.length,1);assert.equal(scenes[0].folder,'ok');
 assert.ok(issues.some(v=>v.includes('missing/')&&v.includes('缺少图集页')));
 assert.ok(issues.some(v=>v.includes('alone/')&&v.includes('缺少同名图集')));
 assert.ok(issues.some(v=>v.includes('重名')));
 assert.equal(issues.filter(v=>v.includes('不安全')).length,bad.length);
 assert.equal(issues.filter(v=>v.includes('图集页路径无效')).length,bad.length);
 for(const path of bad)await assert.rejects(scenes[0].read(path));
 await assert.rejects(scenes[0].read('ok/../ok/page.png'));
});

test('converted WebP is a local alias only, and numbered tracks are matched by metadata',async()=>{
 const files=[...model('d/').slice(0,2),file('d/page.webp','w'),file('music/22.ogg')];
 const {scenes,issues}=await scan(files,lookup);
 assert.deepEqual(issues,[]);assert.equal(scenes[0].cnPages,false);
 assert.equal(await read(scenes[0],'d/page.png'),'w');
 assert.equal(scenes[0].descriptor.music,undefined);
 assert.equal((await scan([...files,file('music/21.ogg')],lookup)).scenes[0].descriptor.music.path,'music/21.ogg');
});
