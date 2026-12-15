'use strict';
// Keep a deadline across rAF callbacks. Reset after a pause or a long frame,
// without running catch-up draws. The animation still uses real elapsed time.
function dueFrame(clock,now,rate){
 const period=1000/rate;
 if(!clock.last||clock.rate!==rate||!Number.isFinite(clock.due)){
  clock.rate=rate;clock.due=now+period;return true;
 }
 if(now+0.65<clock.due)return false;
 clock.due+=period;
 if(clock.due<=now)clock.due=now+period;
 return true;
}
if(typeof module!=='undefined')module.exports=dueFrame;