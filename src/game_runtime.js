// Measured IL2CPP method-table slots for the game client.
globalThis.BhlGameRuntime = (() => {
  const appTypeName='Emberfall.Boot.EmberfallApp, Emberfall.Boot';
  function findApp(module,slots){
    const stack=module.asm;
    const frame=stack.stackSave();
    let app;
    try {
      const scratch=stack.stackAlloc(appTypeName.length+1);
      module.HEAPU8.set(new TextEncoder().encode(appTypeName+'\0'),scratch);
      const name=module.dynCall_iii(slots.text,scratch,0);
      const type=name && module.dynCall_iii(slots.type,name,0);
      if(!type)throw Error('Không tìm thấy kiểu EmberfallApp.');
      app=module.dynCall_iiii(slots.find,type,0,0);
    } finally { stack.stackRestore(frame); }
    return app;
  }
  return Object.freeze({findApp});
})();
