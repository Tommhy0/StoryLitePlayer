'use strict';
const test=require('node:test');
const assert=require('node:assert/strict');
const dueFrame=require('../web/frame-pacing.js');
const rotation=require('../web/rig-rotation.js');
const volume=require('../web/story-rows.js');

test('all Android launchers request landscape in both directions',()=>{
 const fs=require('node:fs'),path=require('node:path');
 // NativeActivity in Pure is generated from the same manifest as Native.
 for(const file of ['android/AndroidManifest.xml','native/android/AndroidManifest.xml']){
  const xml=fs.readFileSync(path.resolve(__dirname,'..',file),'utf8');
  assert.match(xml,/<activity\b[^>]*\bandroid:screenOrientation="sensorLandscape"/,file);
 }
});

test('legacy reader lines become choices recursively, retaining the stage and the cached rows',()=>{
 const fx={slots:[[3,'a','02',3,'','','jump','Music',1]],se:[['bell',12]],t:['blend',100],near:3};
 const reply=['d','（点头）','老师','room','',12,'',fx];
 const rows=[reply,['q',[['left',[],true],['right',[reply],false]],'','room','',12,'',{}]];
 const snapshot=structuredClone(rows);
 const result=volume.prepare(rows,1);
 assert.deepEqual(result[0],['q',[['（点头）',[]]],'','room','',12,'',fx]);
 assert.deepEqual(result[1][1][1][1][0],result[0]);
 assert.equal(result[1][1][0][2],true);
 assert.deepEqual(rows,snapshot);
 assert.deepEqual(volume.prepare(rows,1),result);
});
test('quotes, a named actor, text about motion and bracketed story terms stay literal',()=>{
 const rows=[['n','“只是一句旁白。”',''],['d','谁说我倒下了？','老师','','actor',0,'',{who:3}],
  ['d','（她点头答应了。）[archive.sav]','学生'],['n','画面震动了吗？',''],['s','[FFFFFF]颜色[-]','']];
 assert.deepEqual(volume.prepare(rows,73),rows);
 const similar=Array.from({length:60},()=>['n','“其他语言版本”','']);
 assert.deepEqual(volume.prepare(similar,73),similar);
});
test('legacy cues never produce empty speech, swallow spoken words or mutate an actor snapshot',()=>{
 const actor=[3,'a','01',3,'','','','',1],fx={slots:[actor],who:3};
 const row=t=>['d',t,'学生','park','a',0,'',fx];
 const [speech,bow,shake,st,clear,fall,noActor,emotion,select]=volume.prepare([
  row('04;（点头）好呀！[/i]'),row('（鞠躬）'),['n','（画面晃动）',''],
  ['n','#st;[0,0];instant;1;',''],row('#clearST'),
  ['n','（倒下）','','park','',0,'',{exit:{a:'falldownl'}}],
  ['n','（点头）',''],row('[神态：汗]等下[/tooltip]！'),['n','[ns4 ] 出发','']
 ]);
 assert.equal(speech[1],'好呀！');assert.equal(speech[7].slots[0][6],'greeting');
 for(const r of [bow,shake,st,clear,fall])assert.deepEqual(r.slice(0,3),['fx','','']);
 assert.ok(bow[7].wait>=717);assert.equal(shake[7].shake,1);
 assert.equal(fall[7].exit.a,'falldownl');assert.equal(fall[7].wait,undefined);
 assert.equal(noActor[1],'（点头）');assert.equal(emotion[1],'等下！');
 assert.equal(emotion[7].slots[0][7],'Sweat');assert.deepEqual(actor.slice(6,8),['','']);
 assert.deepEqual(select[1],[['出发',[]]]);
});

test('frame deadlines preserve the requested average across refresh rates',()=>{
 for(const refresh of [50,60,75,90,120,144]){
  for(const fps of [15,30,60]){
   const clock={};let draws=0;
   for(let n=0;n<refresh*10;n++){
    const now=1+1000*n/refresh;
    if(dueFrame(clock,now,fps)){clock.last=now;draws++}
   }
   assert.ok(Math.abs(draws-Math.min(refresh,fps)*10)<=1,refresh+'Hz / '+fps+' fps: '+draws);
  }
 }
});
test('stalls, pausing and frame cap changes do not cause catch-up bursts',()=>{
 const c={last:5,rate:60,due:20};
 assert.equal(dueFrame(c,825,60),true);c.last=825;
 assert.equal(dueFrame(c,826,60),false);
 assert.equal(dueFrame(c,827,30),true);c.last=827;
 assert.equal(dueFrame(c,845,30),false);
 c.last=0;assert.equal(dueFrame(c,846,30),true);
});
test('old non-square UV crops are mapped through both missing rotations',()=>{
 const turn=new Int16Array([0,0,4,0,4,2,0,2]);
 rotation.apply([2,0,2],turn);
 assert.deepEqual([...turn],[0,2,0,0,4,0,4,2]);
 rotation.apply([0,4,2],turn);
 assert.deepEqual([...turn],[4,0,4,2,0,2,0,0]);
});
test('unrelated story artwork does not match a legacy UV signature',()=>{
 const coords=new Int16Array([0,1,4,2]);
 assert.equal(rotation.candidate('test-custom'),false);
 assert.equal(rotation.repair('test-custom','not-a-sampled-atlas',coords),false);
 assert.deepEqual([...coords],[0,1,4,2]);
});

const {head,project,place}=require('../web/emotion-layout.js');
const {names}=require('../web/formats.js');

test('asymmetric crops use a stable face centre and custom art can omit metadata',()=>{
 const ref=head({box:[-444,-1335,1338,1318],parts:{'99':[220,317,221,133]}});
 assert.equal(ref.cx,330.5/1338);
 assert.equal(ref.cy,383.5/1318);
 for(const info of [{},{box:null,parts:null},{box:[0,0,0,0]},{parts:{'02':[0,0,800,1400]}}]){
  const p=project(head(info),{left:440,top:90,width:400,height:630});
  assert.equal(p.x,640);
  const mark=place('Question',p,[p],1280);
  assert.ok(mark.x<p.x&&mark.y<p.y&&mark.size>0);
 }
});

test('all foreground clips stay with their owner in a five-person row',()=>{
 for(const [width,size] of [[1280,72],[1024,76],[390,42],[320,35]]){
  const heads=[5,8,12,16,19].map(n=>({x:width*n/24,y:310,anchor:250,unit:size/200}));
  for(const key of names){
   const marks=heads.map(p=>place(key,p,heads,width));
   for(const [i,m] of marks.entries()){
    assert.ok(m.x>=size*.6&&m.x<=width-size*.6,key);
    for(const p of heads)assert.ok(Math.abs(m.x-heads[i].x)<=Math.abs(m.x-p.x),key);
    if(i)assert.ok(m.x-marks[i-1].x>size*.8,key);
   }
  }
 }
});

test('clip offsets, translation, near scale and rotation follow the portrait',()=>{
 const h=head(),r={left:440,top:90,width:360,height:630};
 const pose=(key,rect=r,turn)=>{const p=project(h,rect,turn);return place(key,p,[p],1280)};
 const base=pose('Question');
 assert.ok(pose('Sigh').y>pose('Chat').y&&pose('Chat').y>base.y);
 assert.ok(pose('Sweat').x>base.x&&pose('Dot').x<base.x);
 const moved=pose('Question',{...r,left:r.left+20,top:r.top-33});
 assert.deepEqual(moved,{x:base.x+20,y:base.y-33,size:base.size});
 assert.ok(Math.abs(pose('Question',{...r,height:r.height*1.17}).size/base.size-1.17)<1e-6);
 const rotated=pose('Question',{left:305,top:225,width:630,height:360},{a:0,b:1});
 assert.ok(Math.abs(rotated.x-(620-(base.y-405)))<1e-6);
 assert.ok(Math.abs(rotated.y-(405+(base.x-620)))<1e-6);
});
