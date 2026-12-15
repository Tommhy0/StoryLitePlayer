// StoryLite WebView2 adapter for ba-click-fx 1.3.9. All coordinates are CSS pixels.
import {BAClickFX} from './vendor/ba-click-fx/fx.js';

const motion=matchMedia('(prefers-reduced-motion: reduce)');
const row=document.createElement('label'),title=document.createElement('span');
const toggle=document.createElement('input');
row.dataset.group='0';
toggle.type='checkbox';
toggle.id='opt-clickFX';
row.append(title,toggle);
document.getElementById('opt-choice').closest('label').after(row);
const key='storylite.clickFX';
let enabled=true;
try{enabled=localStorage.getItem(key)!=='off'}catch{}

let fx,host,pointer=null;
function cancel(){
 if(pointer!==null)fx?.pointerCancel(pointer);
 pointer=null;
}
function release(){
 cancel();
 fx?.destroy();
 host?.remove();
 fx=host=null;
}
function raise(){
 // A manual popover can sit above a modal dialog without taking focus.
 if(host?.showPopover){
  if(host.matches(':popover-open'))host.hidePopover();
  host.showPopover();
 }
}
function mount(){
 if(fx)return true;
 try{
  host=document.createElement('div');
  host.className='ba-fx-host';
  host.setAttribute('aria-hidden','true');
  host.style.cssText='position:fixed;inset:0;width:100vw;height:100vh;margin:0;padding:0;border:0;background:transparent;overflow:hidden;pointer-events:none;z-index:2147483647';
  if(host.showPopover)host.setAttribute('popover','manual');
  document.body.append(host);
  raise();
  fx=new BAClickFX({target:host,inputSource:'manual',outputCompositing:'browser-overlay',
   hostCompositing:'screen',hostCompositingSurface:'dom-backdrop',
   ...(low?{effectBackend:'canvas2d',bloomBackend:'native'}:{})});
  fx.canvas.style.pointerEvents='none';
  return true;
 }catch(err){
  release();
  title.textContent='点击光效（初始化失败）';
  console.warn('ba-click-fx',err);
  return false;
 }
}
function sync(){
 toggle.checked=enabled&&!motion.matches;
 toggle.disabled=motion.matches;
 title.textContent=motion.matches?'点击光效（系统已减少动画）':'点击光效';
 if(!toggle.checked||document.hidden)release();
}
toggle.onchange=()=>{
 enabled=toggle.checked;
 try{localStorage.setItem(key,enabled?'on':'off')}catch{}
 sync();
};
const capture={passive:true,capture:true};
const point=e=>({pointerId:e.pointerId,x:e.clientX,y:e.clientY});
document.addEventListener('pointerdown',e=>{
 if(e.button!==0||!e.isPrimary||!enabled||motion.matches||document.hidden)return;
 if(!mount())return;
 cancel();
 pointer=e.pointerId;
 raise();
 fx.pointerDown(point(e));
},capture);
document.addEventListener('pointermove',e=>{
 if(e.pointerId===pointer&&e.buttons)fx.pointerMove(point(e));
},capture);
window.addEventListener('pointerup',e=>{
 if(e.pointerId===pointer){fx.pointerUp(pointer);pointer=null}
},capture);
window.addEventListener('pointercancel',e=>{if(e.pointerId===pointer)cancel()},capture);
window.addEventListener('blur',cancel);
window.addEventListener('pagehide',release);
document.addEventListener('visibilitychange',sync);
motion.addEventListener('change',sync);
const modals=new MutationObserver(()=>{if(fx)raise()});
for(const dialog of document.querySelectorAll('dialog'))modals.observe(dialog,{attributes:true,attributeFilter:['open']});
sync();
