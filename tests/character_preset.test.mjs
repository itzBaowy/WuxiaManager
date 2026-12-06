import {test} from 'node:test';
import assert from 'node:assert/strict';
import vm from 'node:vm';
import {readFile} from 'node:fs/promises';

const script=(await Promise.all(['game_runtime','character_preset'].map(name=>
  readFile(new URL('../src/'+name+'.js',import.meta.url),'utf8')))).join('\n');
test('returning to character selection invalidates a completed preset, even if the record is reused',()=>{
 const memory=new ArrayBuffer(7200000);
 const m={HEAPU8:new Uint8Array(memory),HEAPU16:new Uint16Array(memory),HEAPU32:new Uint32Array(memory)};
 const put=(address,value)=>{m.HEAPU32[address/4]=value;};
 const app=1024,session=2048,save=4096,record=8192,name=10000,account='test_001',notices=[];
 put(app+16,session);put(session,123456);put(7178656,123456);put(session+28,save);
 put(save+20,record);put(save+12,name);put(record+8,42);put(name+8,account.length);
 m.HEAPU16.set([...account].map(c=>c.charCodeAt(0)),(name+12)/2);
 const instance=new Map(),globals=new Map(),pills=[11,22];let lookups=0,delay=300,tick;
 m.asm={stackSave:()=>256,stackAlloc:()=>512,stackRestore:()=>{}};
 m.dynCall_iii=(slot)=>{
   if(slot===90349)return 101;if(slot===88348)return 102;
   if(slot===33178)return delay;
   return instance.get(slot)??0;
 };
 m.dynCall_iiii=(slot,_session,health)=>{if(slot===67673){lookups++;return app;}return pills[health];};
 m.dynCall_iiiii=(_slot,_session,health,value)=>{pills[health]=value;return 1;};
 m.dynCall_viii=(slot,_session,value)=>{if(slot===33179)delay=value;else instance.set(slot-1,value);};
 const pairs=new Map([[61397,10182],[57031,11087]]);
 m.dynCall_ii=slot=>globals.get(slot)??0;
 m.dynCall_vii=(slot,value)=>globals.set(pairs.get(slot)??slot-1,value);
 const ctx=vm.createContext({TextEncoder,location:{origin:'https://bathoangluc.online',pathname:'/play/'},
   performance:{getEntriesByName:()=>[{}]},BhlBuilds:{documentBuild:()=>'93e26b68c056'},document:{},
   setInterval:f=>{tick=f;return 1;},clearInterval:()=>{},window:{addEventListener(){},efUnity:{Module:m},
     chrome:{webview:{postMessage:msg=>notices.push(msg)}}}});
 vm.runInContext(script,ctx);
 put(save+8,2);
 assert.equal(ctx.BhlCharacterPreset.apply(m,'test_002'),null);assert.equal(delay,300);
 ctx.BhlCharacterPreset.install(account);tick();
 assert.deepEqual(notices,['BHL_PRESET|OK']);assert.deepEqual(pills,[0,0]);assert.equal(delay,5);
 delay=30;const count=lookups;tick();assert.equal(delay,30);assert.equal(lookups,count);
 put(save+8,1);tick();assert.equal(delay,30);put(save+8,2);tick();
 assert.equal(delay,5);assert.equal(notices.length,2);
});
