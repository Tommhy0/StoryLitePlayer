'use strict';
const test=require('node:test');
const assert=require('node:assert/strict');
const tree=require('../web/resources.js');
const store=require('../web/memorial.js');
const file=(relativeName,content='test')=>Object.assign(new Blob([content]),{relativeName});
const folder=(id,model,files,music)=>[
 file('Library/Memorial/'+id+'/memorial.json',JSON.stringify({id,model,version:1,music})),
 ...files.map(path=>file('Library/Memorial/'+id+'/'+path))
];
test('empty installation returns no entries and does not change ordinary imports',async()=>{
 const packs=new Map(),api=store.api(packs);
 assert.deepEqual(await api.list(),[]);
 assert.equal(tree.split([file('Library/Resources/music/12.ogg')])[0].name,'Resources');
});
test('private storage keeps models separate from music, global resources and each other',async()=>{
 const entries=tree.split([
  ...folder('a',{kind:'cubism',entry:'A.model3.json'},['A.model3.json','A.moc3','music/12.ogg'],{path:'music/12.ogg',volume:.4}),
  ...folder('b',{kind:'spine',entry:'B.skel',atlas:'B.atlas'},['B.skel','B.atlas','texture/01.png']),
  file('Library/Resources/music/12.ogg'),file('Library/Official/story.slstory')
 ]);
 assert.equal(entries.length,4);
 assert.equal(entries[0].entries.length,1);
 const packs=new Map(),api=store.api(packs);
 for(const record of entries.slice(2)){
  const pack=await tree.open(tree.cache(record));
  packs.set('dir/'+record.name,pack);
 }
 assert.equal((await api.list()).length,2);
 assert.equal((await api.get('b')).model.kind,'spine');
 assert.equal((await api.get('a')).music.volume,.4);
 assert.equal((await api.read('a','A.moc3')).byteLength,4);
 await assert.rejects(api.read('b','../a/A.moc3'));
 await assert.rejects(api.read('b','A.moc3'));
 packs.delete('dir/memorial/a');
 assert.equal((await api.list()).length,1);
});
test('reject external or missing assets and invalid music loops',async()=>{
 for(const path of ['../a.ogg','https://example.invalid/test.ogg','missing.ogg','song.ogg']){
  const entry=tree.split(folder('test',{kind:'cubism',entry:'x.model3.json'},['x.model3.json','song.ogg'],{path,loopStart:2,loopEnd:1}))[0];
  await assert.rejects(tree.open(entry));
 }
});
