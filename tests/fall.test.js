'use strict';
const test=require('node:test');
const assert=require('node:assert/strict');
const F=require('../web/formats.js');
const volume=require('../web/story-rows.js');
const fixes=require('../web/fall-fixes.js');

test('AA numeric and named actions use the same mirrored fall directions',()=>{
 for(const [action,dir] of [[2,-1],[3,1],['FallDownL',-1],['falldownRight',1],[4,0]]){
  const [line]=F.script({characters:[null,{name:'a',action,appear:6}]});
  assert.equal(F.fallDirection(line.actors[0].action),dir);
  assert.equal(line.actors[0].exit,'d');
 }
 for(const literal of ['falling','down','dl','d','shake',undefined])assert.equal(F.fallDirection(literal),0);
});

test('AA stage instructions address slot indices even when the final position differs',()=>{
 const source={text:'#1;FallDownL\n#3;FallDownR\n说完了。',characters:[null,{name:'a',endingPos:3}]};
 const [line]=F.script(source);
 assert.equal(line.text,'说完了。');
 assert.equal(line.actors[0].action,'falldownl');
 assert.deepEqual(line.cues,[['fall',3,'falldownr']]);
 assert.equal(source.characters[1].action,undefined);
 assert.equal(F.commands('#1;falldownhill').text,'#1;falldownhill');
});

test('place and dialogue in one AA record play a fall once and retain other actors',()=>{
 const [place,line]=F.script({placeText:'门口',text:'看到了。',characters:[
  null,{name:'a',action:2},{name:'b',action:6},{name:'c',action:3}
 ]});
 assert.deepEqual(place.actors.map(a=>a.action),['falldownl','jump','falldownr']);
 assert.deepEqual(line.actors.map(a=>[a.key,a.action]),[['b','']]);
});

test('off-screen speech after an exit clears only the legacy centre placeholder',()=>{
 const slot=[3,'a','01',3,'','','','',1];
 const make=extra=>['d','还在吗？','甲','room','a',1,'',{slots:[slot],exit:{a:'falldownr'},...extra}];
 const input=[make(),make({who:3}),make({slots:[[...slot.slice(0,6),'falldownl','',1]]}),
  make({slots:[slot,[1,'b','02',1]]}),make({exit:{a:'d'}})];
 const snapshot=structuredClone(input);
 const output=volume.prepare(input,1);
 assert.deepEqual(output[0][7].slots,[]);
 assert.equal(output[0][7].exit.a,'falldownr');
 assert.deepEqual(output.slice(1),input.slice(1));
 assert.deepEqual(input,snapshot);
});

test('a reused episode number and row index never trigger a fix on differing content',()=>{
 const row=['d','另一个版本','甲','room','b',1,'',{slots:[[1,'b','02',1]],exit:{a:'falldownr'},se:[]}];
 for(const [ep,index] of [[1865,0],[182,57]]){
  const source=Array(index).fill(['n','上文','']).concat([row]);
  const result=volume.prepare(source,ep);
  const snapshot=structuredClone(result);
  fixes.prepare(source,result,ep,1783);
  assert.deepEqual(fixes.expand(result),snapshot);
 }
});
