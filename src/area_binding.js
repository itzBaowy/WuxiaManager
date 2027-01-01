// Unity wasm32 / IL2CPP metadata v39. Resolve methods and fields from this
// instance's registered assemblies. No game release IDs or method-table slots.
globalThis.bhlCreateGameBinding = (() => {
  const layouts=new WeakMap();
  const core=[
    ['mscorlib.dll','System.Runtime.InteropServices','Marshal',
      {text:['PtrToStringAnsi','ptr']},{}],
    ['mscorlib.dll','System','Type',{type:['GetType','typeName'],typeChecked:['GetType','typeName','throwOnError']},{}],
    ['UnityEngine.CoreModule.dll','UnityEngine','Object',
      {find:['FindFirstObjectByType','type','findObjectsInactive'],
       findAll:['FindObjectsByType','type','findObjectsInactive','sortMode']},{}]
  ];
  const alternatives=new Map([['typeChecked','type'],['findAll','find']]);
  function resolve(module,assemblies){
    const bytes=module.HEAPU8, words=module.HEAPU32,tables=Object.values(module.asm)
      .filter(value=>value instanceof WebAssembly.Table);
    if(tables.length!==1) return null;
    const table=tables[0];
    const dv=new DataView(bytes.buffer,bytes.byteOffset,bytes.byteLength);
    const u32=a=>dv.getUint32(a,true), u16=a=>dv.getUint16(a,true);
    const fail=()=>{throw Error('Incompatible game metadata');};
    function section(base,id,stride){
      const entry=base+8+12*id,start=base+u32(entry),length=u32(entry+4),count=u32(entry+8);
      if(start<base+380||start+length>bytes.length||!count||(stride&&length!==count*stride))fail();
      return {start,count,end:start+length};
    }
    let layout=layouts.get(module);
    if(!layout){
      let strings,methods,params,fields,types,images,metadata;
      for(let i=words.indexOf(0xfab11baf);i>=0;i=words.indexOf(0xfab11baf,i+1)){
        const base=i*4;
        if(words[i+1]!==39||words[i+2]!==380)continue;
        try{
          strings=section(base,2,0);methods=section(base,5,30);params=section(base,10,10);
          fields=section(base,11,10);types=section(base,19,76);images=section(base,20,36);
          metadata=base;break;
        }catch{images=null;}
      }
      if(!images)fail();
      layout={strings,methods,params,fields,types,images,metadata,modules:new Map()};
    }
    const {strings,methods,params,fields,types,images,metadata,modules}=layout;
    function stringIs(at,name,end){
      if(at<0||at+name.length>=end||bytes[at+name.length]!==0)return false;
      for(let i=0;i<name.length;i++)if(bytes[at+i]!==name.charCodeAt(i))return false;
      return true;
    }
    const named=(address,name)=>stringIs(strings.start+u32(address),name,strings.end);
    function row(section,index,stride){
      if(index<0||index>=section.count)fail();
      return section.start+index*stride;
    }
    function arrayPointer(address,n){
      const ptr=u32(address);
      if(!ptr||ptr%4||ptr+4*n>bytes.length)fail();
      return ptr;
    }
    // Adjacent count/pointer pairs in Il2CppMetadataRegistration describe
    // per-type field offsets and type sizes. Reject ambiguous candidates.
    let fieldTables=layout.fieldTables;
    if(!fieldTables){
      fieldTables=0;
      for(let i=words.indexOf(types.count);i>=0;i=words.indexOf(types.count,i+1)){
        if(words[i+2]!==types.count)continue;
        if(!words[i+1]||words[i+1]%4||!words[i+3]||words[i+3]%4||
           words[i+1]+types.count*4>bytes.length||words[i+3]+types.count*4>bytes.length)continue;
        if(fieldTables&&fieldTables!==words[i+1])fail();
        fieldTables=words[i+1];
      }
      if(!fieldTables){
        // Optimized clients can omit the registration pairs. Match the complete
        // static field vector to the metadata, including every empty type.
        const counts=Uint16Array.from({length:types.count},(_,i)=>u16(row(types,i,76)+56));
        const first=counts.findIndex(n=>n>0),empty=counts.indexOf(0);
        if(first<0||empty<0)fail();
        for(let j=1;j+types.count<=metadata/4;j++){
          if(!words[j+first]||words[j+empty])continue;
          let k=0;
          for(;k<counts.length;k++){
            const ptr=words[j+k],n=counts[k];
            if(n===0?ptr!==0:(!ptr||ptr%4||ptr+n*4>metadata))break;
          }
          if(k!==counts.length)continue;
          if(fieldTables)fail();
          fieldTables=j*4;
        }
        if(!fieldTables)fail();
      }
      layout.fieldTables=fieldTables;
      layouts.set(module,layout);
    }
    function assembly(name){
      if(modules.has(name))return modules.get(name);
      let result;
      for(let i=0;i<images.count;i++){
        const a=row(images,i,36);
        if(!named(a,name))continue;
        const first=u16(a+8),count=u32(a+10);
        if(result||!count||first+count>types.count)fail();
        let maxRid=0;
        for(let j=first;j<first+count;j++){
          const t=row(types,j,76),n=u16(t+52);
          if(n){
            const last=row(methods,u32(t+24)+n-1,30);
            maxRid=Math.max(maxRid,u32(last+18)&0xffffff);
          }
        }
        if(!maxRid)fail();
        let slots=0;
        // A codegen module starts with its DLL name, method count, and slot array.
        for(let j=words.indexOf(maxRid);j>=0;j=words.indexOf(maxRid,j+1)){
          if(j===0||!stringIs(words[j-1],name,bytes.length))continue;
          const ptr=arrayPointer((j+1)*4,maxRid);
          if(slots&&ptr!==slots)fail();
          slots=ptr;
        }
        if(!slots)fail();
        result={first,count,maxRid,slots};
      }
      if(!result)fail();
      modules.set(name,result);return result;
    }
    const slots={}, offsets={capacity:12,data:16}; // wasm32 managed array header
    for(const [dll,ns,typeName,wantedMethods,wantedFields] of assemblies){
      const mod=assembly(dll);
      let type=-1;
      for(let i=mod.first;i<mod.first+mod.count;i++){
        const t=row(types,i,76);
        if(named(t,typeName)&&named(t+4,ns)){if(type!==-1)fail();type=i;}
      }
      if(type<0)fail();
      const t=row(types,type,76);
      for(const [key,[name,...parameters]] of Object.entries(wantedMethods)){
        if(alternatives.has(key)&&slots[alternatives.get(key)])continue;
        for(let i=0;i<u16(t+52);i++){
          const m=row(methods,u32(t+24)+i,30);
          if(!named(m,name)||u16(m+4)!==type||u16(m+16)!==65535||u16(m+28)!==parameters.length)continue;
          if(!parameters.every((s,j)=>named(row(params,u32(m+12)+j,10),s)))continue;
          const token=u32(m+18),rid=token&0xffffff;
          if((token>>>24)!==6||!rid||rid>mod.maxRid||slots[key])fail();
          const slot=u32(mod.slots+(rid-1)*4);
          const fn=slot&&slot<table.length&&table.get(slot);
          const arity=parameters.length+((u16(m+22)&16)?1:2);
          if(typeof fn!=='function'||fn.length!==arity)fail();
          slots[key]=slot;
        }
        if(!slots[key]&&!(key==='type'&&wantedMethods.typeChecked||key==='find'&&wantedMethods.findAll))fail();
      }
      for(const [key,spec] of Object.entries(wantedFields)){
        const byteField=Array.isArray(spec)&&spec[1]==='byte';
        const name=byteField?spec[0]:spec;
        const count=u16(t+56),fld=arrayPointer(fieldTables+4*type,count);
        for(let i=0;i<count;i++){
          if(!named(row(fields,u32(t+20)+i,10),name))continue;
          // For open generic List<T> the registration has no instantiated offsets.
          // On wasm32 these first two fields follow the two-word object header.
          const listField=key==='items'||key==='size';
          if(listField&&i!==(key==='items'?0:1))fail();
          const offset=listField?8+i*4:u32(fld+4*i);
          if(offset<8||(!byteField&&offset%4)||offset>65532||key in offsets)fail();
          offsets[key]=offset;
        }
        if(!(key in offsets))fail();
      }
    }
    return {slots,offsets};
  }
  return features=>{
    const cache=new WeakMap(),assemblies=core.concat(features);
    return module=>{
      if(cache.has(module))return cache.get(module);
      let result=null;
      try{result=resolve(module,assemblies);}catch{}
      if(result)cache.set(module,result);
      return result;
    };
  };
})();

globalThis.bhlAreaBinding=bhlCreateGameBinding([
    ['Emberfall.Boot.dll','Emberfall.Boot','EmberfallApp',{}, {session:'session',ui:'ui'}],
    ['Emberfall.State.dll','Emberfall.State','GameSession',{}, {save:'<State>k__BackingField'}],
    ['Emberfall.State.dll','Emberfall.State','GameState',{}, {phase:'Phase'}],
    ['Emberfall.State.dll','Emberfall.State','ShardView',{}, {rows:'Rows'}],
    ['Emberfall.State.dll','Emberfall.State','ShardRow',{}, {shard:'Shard'}],
    ['Emberfall.UI.dll','Emberfall.UI','UiRoot',{hud:['get_Hud']},{}],
    ['Emberfall.UI.dll','Emberfall.UI','Hud',{toggle:['ToggleKhuPicker']},{}],
    ['Emberfall.UI.dll','Emberfall.UI','KhuPicker',
      {current:['get_Current'],open:['get_IsOpen'],travel:['get_ForTravel'],list:['List'],
       refresh:['Refresh'],clicked:['Clicked','i']},{pickerUi:'ui',shown:'shown'}],
    ['mscorlib.dll','System.Collections.Generic','List`1',{}, {items:'_items',size:'_size'}]
]);
