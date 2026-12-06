/* Unity frame hooks / GL entry points measured in framework 442b85214601.
   10/15 retain the legacy cap. VPS1/2 gate rendering only; VPS Max3 caps updates at30. */
globalThis.createBhlEco = function createBhlEco(options) {
  'use strict';
  const now=options.now || (()=>performance.now());
  const writes=['drawArrays','drawElements','drawArraysInstanced','drawElementsInstanced',
    'drawRangeElements','clear','clearBufferfi','clearBufferfv','clearBufferiv','clearBufferuiv',
    'blitFramebuffer','invalidateFramebuffer','invalidateSubFramebuffer'];
  let mode=0,module=null,original,postOriginal,hook,postHook,last=-Infinity,lastRender=-Infinity,boostUntil=0;
  let attempted=0,executed=0,skipped=0,renderFrames=0,drawn=0,suppressed=0,low=false,disposed=false;
  let gl=null,bindings=[],inside=false,render=true,renderReady=false;
  const vps=()=>mode===1||mode===2||mode===3;
  const boosted=()=>now()<boostUntil;
  function memory(value){if(low!==value){low=value;options.memory?.(value);}}
  function restoreGl(){
    for(const b of bindings)if(b.owner[b.name]===b.wrapper){
      if(b.descriptor)Object.defineProperty(b.owner,b.name,b.descriptor);else delete b.owner[b.name];
    }
    bindings=[];gl=null;renderReady=false;
  }
  function attachGl(){
    const next=module?.ctx;
    if(next===gl&&bindings.length)return;
    restoreGl();
    if(!next||typeof next.drawElements!=='function'||typeof next.drawArrays!=='function')return;
    gl=next;
    try{
      for(const name of writes){
        const fn=gl[name];if(typeof fn!=='function')continue;
        const descriptor=Object.getOwnPropertyDescriptor(gl,name),owner=gl;
        const wrapper=function(...args){
          if(inside&&vps()&&renderReady&&!render){++suppressed;return;}
          if(name.startsWith('draw'))++drawn;
          return Reflect.apply(fn,this,args);
        };
        Object.defineProperty(owner,name,{value:wrapper,writable:true,configurable:true});
        bindings.push({owner,name,descriptor,wrapper});
      }
      renderReady=true;
    }catch{restoreGl();}
  }
  function detach(){
    inside=false;restoreGl();
    if(module&&module.preMainLoop===hook)module.preMainLoop=original;
    if(module&&module.postMainLoop===postHook)module.postMainLoop=postOriginal;
    module=null;hook=postHook=original=postOriginal=undefined;last=lastRender=-Infinity;
  }
  function sync(){
    if(disposed)return;
    const ready=!!options.ready(),allowed=!vps()||options.renderReady?.()!==false;
    const next=ready&&mode&&allowed?options.module():null;
    if(module!==next){
      detach();module=next;
      if(module){
        original=module.preMainLoop;postOriginal=module.postMainLoop;
        hook=function(...args){
          inside=false;++attempted;
          const result=typeof original==='function'?Reflect.apply(original,this,args):undefined;
          if(result===false)return false;
          const time=now();
          const cap=mode===3?30:mode===10||mode===15?mode:0;
          if(cap&&time-last+.01<1000/cap){++skipped;return false;}
          last=time;++executed;
          render=!vps()||!renderReady||boosted()||lastRender===-Infinity||mode===1&&time-lastRender+.01>=1000;
          if(render){lastRender=time;++renderFrames;}
          inside=true;
          return result;
        };
        postHook=function(...args){
          try{return typeof postOriginal==='function'?Reflect.apply(postOriginal,this,args):undefined;}
          finally{inside=false;}
        };
        module.preMainLoop=hook;module.postMainLoop=postHook;
      }
    }
    if(module&&vps()&&options.renderReady?.()!==false)attachGl();else restoreGl();
    memory(!!module&&mode!==0&&!boosted());
  }
  function setMode(value){
    if(![0,1,2,3,10,15].includes(value))throw new Error('INVALID_ECO_MODE');
    if(mode!==value){mode=value;sampleMode=-1;last=lastRender=-Infinity;}
    sync();return stats();
  }
  function interact(){boostUntil=now()+5000;lastRender=-Infinity;render=true;sync();}
  function stats(){
    const observed=module||options.module?.();
    let renderer='',version='';
    try{const c=observed?.ctx,ext=c?.getExtension?.('WEBGL_debug_renderer_info');
      renderer=String(c?.getParameter?.(ext?.UNMASKED_RENDERER_WEBGL||0x1f01)||'');
      version=String(c?.getParameter?.(0x1f02)||'');}catch{}
    return {mode,attached:!!module,attempted,executed,skipped,memoryLow:low,boosted:boosted(),
      renderOnly:mode===1||mode===2,updateCap:mode===3?30:mode===10||mode===15?mode:0,
      renderHooked:renderReady,renderFrames,drawCalls:drawn,suppressedGlCalls:suppressed,
      reducedResolution:false,devicePixelRatio:observed?.devicePixelRatio??null,
      canvasWidth:observed?.canvas?.width??0,canvasHeight:observed?.canvas?.height??0,
      heapBytes:observed?.HEAPU8?.buffer?.byteLength??0,renderer,glVersion:version};
  }
  let sampleMode=-1, sampleStart=0, sampleFrames=0;
  function sampleRate(){
    const time=now();
    if(!mode||!module||(vps()&&!renderReady)){
      sampleMode=-1;
      return {mode,rate:-1};
    }
    if(sampleMode!==mode){
      sampleMode=mode;sampleStart=time;sampleFrames=renderFrames;
      return {mode,rate:-1};
    }
    if(time-sampleStart<2000)return null;
    const rate=Math.round((renderFrames-sampleFrames)*1000/(time-sampleStart));
    sampleStart=time;sampleFrames=renderFrames;
    return {mode,rate};
  }
  function dispose(){detach();memory(false);disposed=true;}
  return Object.freeze({setMode,interact,sync,stats,sampleRate,dispose});
};
if(typeof window!=='undefined'&&!globalThis.BhlEco){
  const correctWorld=()=>location.origin==='https://bathoangluc.online'&&location.pathname==='/play/'&&
    performance.getEntriesByName('ef:world').length>0;
  let documentBuild;
  const build=()=>documentBuild ||= globalThis.BhlBuilds?.documentBuild(document);
  const ready=()=>correctWorld()&&globalThis.BhlBuilds?.supports('eco',build());
  globalThis.BhlEco=createBhlEco({ready,module:()=>window.efUnity?.Module||null,
    renderReady:()=>globalThis.BhlBuilds?.supports('renderEco',build()),
    memory:low=>window.chrome?.webview?.postMessage('BHL_ECO|'+(low?'LOW':'NORMAL'))});
  BhlEco.setMode(globalThis.__bhlEcoInitial||0);
  let lastReport='';
  const timer=setInterval(()=>{
    BhlEco.sync();
    if(location.origin!=='https://bathoangluc.online'||location.pathname!=='/play/')return;
    const sample=BhlEco.sampleRate();
    if(!sample)return;
    let rate=sample.rate;
    if(rate<0&&sample.mode&&correctWorld()&&build()&&(!ready()||([1,2,3].includes(sample.mode)&&!BhlBuilds.supports('renderEco',build()))))rate=-2;
    const message='BHL_FPS|'+sample.mode+'|'+rate;
    if(message!==lastReport||rate>=0){
      window.chrome?.webview?.postMessage(message);
      lastReport=message;
    }
  },1000);
  for(const name of ['pointerdown','keydown','wheel','resize'])window.addEventListener(name,()=>BhlEco.interact(),{capture:true,passive:true});
  window.addEventListener('pagehide',()=>{clearInterval(timer);BhlEco.dispose();},{once:true});
}
