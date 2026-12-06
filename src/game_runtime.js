// Measured IL2CPP method-table slots for the game client.
globalThis.BhlGameRuntime = (() => {
  const build='93e26b68c056';
  const appTypeName='Emberfall.Boot.EmberfallApp, Emberfall.Boot';
  const presetSlots={text:90349,type:88348,find:67673};
  function findApp(module,slots=presetSlots){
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
  return Object.freeze({build,findApp});
})();
