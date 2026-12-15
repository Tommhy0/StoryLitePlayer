'use strict';
const {test}=require('node:test');
const assert=require('node:assert/strict');
global.window=global;
require('../web/memorial-index.js');
const {read,apply,parse}=MemorialIndex;
const rows=[['n','a'],['q',[['b',[['d','c']]]]],['n','d']];
function sample(){
 return {version:1,catalog:{Probe_home:{title:'Probe',offset:.6,bgm:7}},
  focus:{Probe_home:900},episodes:{1:{key:'Probe_home',character:50,schedule:51,
   length:3,shape:BondCueShape(rows),cues:[[0,'Idle_01'],['1/0/0','Talk_01_M'],[2,null]],
   lead:200,timing:{'1/0/0':100},repairs:[[0,1,'Talk_01_M',1000]]}}};
}
test('no built-in scenes or timings, imported data survives structured cloning and can be removed',async()=>{
 assert.equal(MemorialIndex.info,null);
 assert.deepEqual(Object.keys(BondCues),[]);
 const data=await read(new Blob([JSON.stringify(sample())]));
 apply(parse(structuredClone(data)));
 assert.deepEqual(MemorialIndex.info,{models:1,episodes:1});
 assert.equal(MemorialCatalog.probe_home.title,'Probe');
 assert.equal(MemorialFocus.probe_home,900);
 assert.equal(BondCues[1].shape,BondCueShape(rows));
 assert.notEqual(BondCues[1].shape,BondCueShape(rows.slice(1)));
 assert.deepEqual(BondCues[1].cues[1],['1/0/0','Talk_01_M']);
 apply(null);
 for(const table of [BondCues,MemorialCatalog,MemorialFocus])assert.deepEqual(Object.keys(table),[]);
});
test('only validated metadata can be loaded, and invalid imports cannot replace an active index',async()=>{
 apply(parse(sample()));
 for(const change of [
  d=>d.version=77,d=>d.episodes[1].key='../other',d=>d.episodes[1].timing={0:-1},
  d=>d.episodes[1].cues[0][0]=4,d=>d.episodes[1].repairs[0][1]=10,
  d=>d.episodes[1].silent={at:1,events:[[0,'Idle_01'],[0,null]]},
  d=>d.catalog.Probe_home.offset=2,d=>d.focus.Probe_home=4000
 ]){
  const data=sample();change(data);assert.throws(()=>parse(data));
 }
 await assert.rejects(read(new Blob(['window.foo = 1'])));
 await assert.rejects(read({size:3000000}));
 assert.throws(()=>parse(JSON.parse('{"version":1,"catalog":{"__proto__":{"title":"bad"}}}')));
 assert.equal(MemorialCatalog.probe_home.title,'Probe');
 apply(null);
});
