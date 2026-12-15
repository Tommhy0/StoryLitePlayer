'use strict';
const test=require('node:test');
const assert=require('node:assert/strict');
const dueFrame=require('../web/frame-pacing.js');
const rotation=require('../web/rig-rotation.js');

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