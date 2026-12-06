import {test} from 'node:test';
import assert from 'node:assert/strict';
import {readFile} from 'node:fs/promises';
import vm from 'node:vm';
const source=await readFile(new URL('../src/eco.js',import.meta.url),'utf8');
function setup(){
 const ctx=vm.createContext({});vm.runInContext(source,ctx);
 let time=0,ready=true,calls=0,answer;const memory=[];
 const original=function(){assert.equal(this,mod);++calls;return answer;},mod={preMainLoop:original};
 const eco=ctx.createBhlEco({now:()=>time,ready:()=>ready,module:()=>mod,memory:v=>memory.push(v)});
 return {eco,mod,original,memory,clock:v=>time=v,ready:v=>ready=v,answer:v=>answer=v,calls:()=>calls};
}
test('caps Unity work at 10/15 per second while preserving every original pre-frame callback',()=>{
 for(const cap of [10,15]){const s=setup();s.eco.setMode(cap);let frames=0;
  for(let n=0;n<60;n++){s.clock(n*1000/60);if(s.mod.preMainLoop()!==false)++frames;}
  assert.equal(frames,cap);assert.equal(s.calls(),60);assert.equal(s.eco.stats().skipped,60-cap);
 }
});
test('does not attach before world readiness; normal mode and original false return are preserved',()=>{
 const s=setup();s.ready(false);s.eco.setMode(10);assert.equal(s.mod.preMainLoop,s.original);
 s.ready(true);s.eco.sync();s.eco.setMode(0);
 for(let n=0;n<10;n++)assert.notEqual(s.mod.preMainLoop(),false);
 s.answer(false);assert.equal(s.mod.preMainLoop(),false);
});
test('repeated input preserves the selected FPS cap and temporarily restores normal memory',()=>{
 const s=setup();s.eco.setMode(10);assert.deepEqual(s.memory,[true]);
 s.eco.interact();assert.deepEqual(s.memory,[true,false]);
 let frames=0;
 for(let n=0;n<60;n++){s.clock(n*1000/60);s.eco.interact();s.eco.setMode(10);if(s.mod.preMainLoop()!==false)++frames;}
 assert.equal(frames,10);
 s.clock(6000);s.eco.sync();assert.deepEqual(s.memory,[true,false,true]);
 s.eco.setMode(0);assert.equal(s.eco.stats().memoryLow,false);
});
test('disposal restores original hook; it leaves a later owner hook intact and rejects invalid modes',()=>{
 const s=setup();s.eco.setMode(15);for(const value of [5,30,'10',NaN])assert.throws(()=>s.eco.setMode(value));
 s.eco.dispose();assert.equal(s.mod.preMainLoop,s.original);
 const other=setup();other.eco.setMode(10);const replacement=()=>{};other.mod.preMainLoop=replacement;
 other.eco.dispose();assert.equal(other.mod.preMainLoop,replacement);
});

function drawing(){
 let time=0,pre=0,post=0,draw=0,clear=0;
 const ctx=vm.createContext({});vm.runInContext(source,ctx);
 const gl={drawArrays(){assert.equal(this,gl);++draw;return 17;},drawElements(){++draw;},clear(){++clear;}};
 const original=gl.drawArrays,mod={ctx:gl,devicePixelRatio:.75,preMainLoop(){++pre;},postMainLoop(){++post;}};
 const eco=ctx.createBhlEco({now:()=>time,ready:()=>true,module:()=>mod});
 const tick=t=>{time=t;eco.sync();if(mod.preMainLoop()!==false){gl.clear(1);gl.drawArrays(1,2,3);mod.postMainLoop();}};
 return {eco,mod,gl,original,tick,clock:t=>time=t,counts:()=>({pre,post,draw,clear})};
}
test('VPS 1 FPS preserves every simulation/post callback while cutting only GL rendering',()=>{
 const s=drawing();s.eco.setMode(1);
 for(let n=0;n<180;n++)s.tick(n*1000/60);
 assert.deepEqual(s.counts(),{pre:180,post:180,draw:3,clear:3});
 assert.equal(s.eco.stats().skipped,0);assert.equal(s.mod.devicePixelRatio,.75);
 assert.equal(s.eco.stats().renderFrames,3);
});
test('on-demand mode keeps simulation alive, restores rendering/resolution for input and detaches cleanly',()=>{
 const s=drawing();s.eco.setMode(2);for(let n=0;n<60;n++)s.tick(n*1000/60);
 assert.equal(s.counts().draw,1);assert.equal(s.counts().pre,60);
 // GL operations outside Unity frames (e.g. asynchronous asset upload) remain intact.
 assert.equal(s.gl.drawArrays(),17);assert.equal(s.counts().draw,2);
 s.eco.interact();assert.equal(s.mod.devicePixelRatio,.75);
 for(let n=60;n<120;n++)s.tick(n*1000/60);
 assert.equal(s.counts().draw,62);
 s.clock(7000);s.eco.sync();assert.equal(s.mod.devicePixelRatio,.75);
 s.eco.setMode(0);assert.equal(s.gl.drawArrays,s.original);assert.equal(s.mod.devicePixelRatio,.75);
});
test('VPS Max explicitly caps updates at30, renders on demand, and preserves viewport density',()=>{
 const s=drawing();s.eco.setMode(3);for(let n=0;n<180;n++)s.tick(n*1000/60);
 assert.equal(s.counts().pre,180);assert.equal(s.counts().post,90);
 assert.equal(s.counts().draw,1);assert.equal(s.eco.stats().executed,90);
 assert.equal(s.eco.stats().updateCap,30);assert.equal(s.eco.stats().renderOnly,false);
 assert.equal(s.mod.devicePixelRatio,.75);
 s.eco.interact();for(let n=180;n<240;n++)s.tick(n*1000/60);
 assert.equal(s.counts().post,120);assert.equal(s.counts().draw,31);
});
test('releases its own WebGL wrappers and keeps later owners intact',()=>{
 const s=drawing();s.eco.setMode(1);const other=()=>21;s.gl.drawArrays=other;
 s.eco.dispose();assert.equal(s.gl.drawArrays,other);assert.equal(s.mod.devicePixelRatio,.75);
});
test('VPS Max caps updates while waiting for WebGL and attaches when it becomes available',()=>{
 const s=setup();s.eco.setMode(3);
 for(let i=0;i<60;i++){s.clock(i*1000/60);s.mod.preMainLoop();}
 assert.equal(s.eco.stats().executed,30);assert.equal(s.eco.stats().renderHooked,false);
 s.mod.ctx={drawArrays(){},drawElements(){}};s.eco.sync();assert.equal(s.eco.stats().renderHooked,true);
});
test('all modes attach in-world without a build registry and restore on leaving the game',()=>{
 for(const mode of [1,2,3,10,15])for(const scripts of [[],[{textContent:'var build="ffffffffffff";'}]]){
  const mod={preMainLoop(){},ctx:{drawArrays(){},drawElements(){}}};
  const original=mod.preMainLoop;
  const ctx=vm.createContext({location:{origin:'https://bathoangluc.online',pathname:'/play/'},
    document:{scripts},performance:{now:()=>0,getEntriesByName:()=>[]},
    setInterval:()=>1,clearInterval:()=>{},__bhlEcoInitial:mode});
  ctx.window=ctx;ctx.efUnity={Module:mod};ctx.addEventListener=()=>{};
  vm.runInContext(source,ctx);assert.equal(mod.preMainLoop,original);
  ctx.performance.getEntriesByName=()=>[{}];ctx.BhlEco.sync();assert.notEqual(mod.preMainLoop,original);
  assert.equal(ctx.BhlEco.stats().renderHooked,[1,2,3].includes(mode));
  ctx.location.origin='https://example.com';ctx.BhlEco.sync();assert.equal(mod.preMainLoop,original);
 }
});
test('card FPS counts eligible render frames across mode changes',()=>{
 const s=drawing();s.eco.setMode(1);
 assert.equal(s.eco.sampleRate().rate,-1);
 for(let n=0;n<120;n++)s.tick(n*1000/60);
 s.clock(2000);assert.equal(s.eco.sampleRate().rate,1);
 s.eco.setMode(10);assert.equal(s.eco.sampleRate().rate,-1);
 for(let n=0;n<120;n++)s.tick(2000+n*1000/60);
 s.clock(4000);assert.equal(s.eco.sampleRate().rate,10);
});
