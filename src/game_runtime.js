// Unity wasm32. Use the framework's own stack helpers even on minified builds.
globalThis.BhlGameRuntime = (() => {
  const appTypeName='Emberfall.Boot.EmberfallApp, Emberfall.Boot';
  function withBytes(module,bytes,callback){
    const stack=module.asm;
    if(typeof stack.stackSave==='function'&&typeof stack.stackRestore==='function'&&typeof stack.stackAlloc==='function'){
      const mark=stack.stackSave();
      try{
        const p=stack.stackAlloc(bytes.length);
        module.HEAPU8.set(bytes,p);
        return callback(p);
      }finally{stack.stackRestore(mark);}
    }
    // Emscripten ccall copies array arguments to the stack for one synchronous call.
    // Defer callback errors until ccall has restored its stack.
    if(typeof module.ccall!=='function'||'_bhlScratch' in module)throw Error('Unity stack unavailable');
    let called=false,result,failure;
    module._bhlScratch=p=>{
      called=true;
      try{result=callback(p);}catch(error){failure={error};}
    };
    try{module.ccall('bhlScratch',null,['array'],[bytes]);}
    finally{delete module._bhlScratch;}
    if(failure)throw failure.error;
    if(!called)throw Error('Unity scratch unavailable');
    return result;
  }
  function findApp(module,slots){
    return withBytes(module,new TextEncoder().encode(appTypeName+'\0'),scratch=>{
      const name=module.dynCall_iii(slots.text,scratch,0);
      const type=name&&(slots.typeChecked?module.dynCall_iiii(slots.typeChecked,name,0,0)
        :module.dynCall_iii(slots.type,name,0));
      if(!type)throw Error('Không tìm thấy kiểu EmberfallApp.');
      if(!slots.findAll)return module.dynCall_iiii(slots.find,type,0,0);
      const array=module.dynCall_iiiii(slots.findAll,type,0,0,0);
      const words=module.HEAPU32;
      if(!array||array%4||array+20>words.byteLength||words[array/4+3]!==1)return 0;
      return words[array/4+4];
    });
  }
  return Object.freeze({findApp,withBytes});
})();
