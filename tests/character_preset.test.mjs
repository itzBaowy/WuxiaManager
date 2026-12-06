import {test} from 'node:test';
import assert from 'node:assert/strict';
import vm from 'node:vm';
import {readFile} from 'node:fs/promises';

const script=(await Promise.all(['game_runtime','character_preset'].map(name=>
  readFile(new URL('../src/'+name+'.js',import.meta.url),'utf8')))).join('\n');
test('returning to character selection invalidates a completed preset, even if the record is reused',()=>{
 const memory=new ArrayBuffer(32768);
 const m={HEAPU8:new Uint8Array(memory),HEAPU16:new Uint16Array(memory),HEAPU32:new Uint32Array(memory)};
 const put=(address,value)=>{m.HEAPU32[address/4]=value;};
 const app=1024,session=2048,save=4096,record=8192,name=10000,account='test_001',notices=[];
 put(app+16,session);put(session,16384);put(16384+8,17408);put(16384+12,17500);
 m.HEAPU8.set(new TextEncoder().encode('GameSession'),17408);
 m.HEAPU8.set(new TextEncoder().encode('Emberfall.State'),17500);put(session+28,save);
 put(save+20,record);put(save+12,name);put(record+8,42);put(name+8,account.length);
 m.HEAPU16.set([...account].map(c=>c.charCodeAt(0)),(name+12)/2);
 const instance=new Map(),globals=new Map(),pills=[11,22];let lookups=0,delay=300,tick;
 m.asm={stackSave:()=>256,stackAlloc:()=>512,stackRestore:()=>{}};
 const binding={offsets:{appSession:16,save:28,worldPhase:8,account:12,character:20,id:8},slots:{}};
 const mockBinding=spec=>{
   for(const [,,,methods] of spec)for(const key of Object.keys(methods))binding.slots[key]=key;
   Object.assign(binding.slots,{text:'text',find:'find',type:'type'});
   return ()=>binding;
 };
 m.dynCall_iii=(slot)=>{
   if(slot==='text')return 101;if(slot==='type')return 102;
   if(slot==='delay')return delay;
   return instance.get(slot)??0;
 };
 m.dynCall_iiii=(slot,_session,health)=>{if(slot==='find'){lookups++;return app;}return pills[health];};
 m.dynCall_iiiii=(_slot,_session,health,value)=>{pills[health]=value;return 1;};
 m.dynCall_viii=(slot,_session,value)=>{
   if(slot==='setDelay')delay=value;
   else if(slot==='setQuestPath'){assert.equal(m.HEAPU8[value],1);assert.equal(m.HEAPU8[value+1],0);instance.set('pathOn',0);}
   else instance.set(slot.replace(/\.set$/,''),value);
 };
 instance.set('pathOn',1);
 m.dynCall_ii=slot=>globals.get(slot)??0;
 m.dynCall_vii=(slot,value)=>globals.set(slot.replace(/\.set$/,''),value);
 const ctx=vm.createContext({TextEncoder,location:{origin:'https://bathoangluc.online',pathname:'/play/'},
   performance:{getEntriesByName:()=>[{}]},bhlCreateGameBinding:mockBinding,document:{},
   setInterval:f=>{tick=f;return 1;},clearInterval:()=>{},window:{addEventListener(){},efUnity:{Module:m},
     chrome:{webview:{postMessage:msg=>notices.push(msg)}}}});
 vm.runInContext(script,ctx);
 put(save+8,2);
 assert.equal(ctx.BhlCharacterPreset.apply(m,'test_002'),null);assert.equal(delay,300);
 ctx.BhlCharacterPreset.install(account);tick();
 assert.deepEqual(notices,['BHL_PRESET|OK']);assert.equal(globals.get('GraphicsQuality.Light'),1);assert.equal(instance.get('GameSession.AutoHpBelow'),50);assert.deepEqual(pills,[0,0]);assert.equal(delay,5);
 delay=30;const count=lookups;tick();assert.equal(delay,30);assert.equal(lookups,count);
 put(save+8,1);tick();assert.equal(delay,30);put(save+8,2);tick();
 assert.equal(delay,5);assert.equal(notices.length,2);
});

test('an incompatible settings schema reports the error before modifying character data',()=>{
 let tick;
 const messages=[];
 const ctx=vm.createContext({bhlCreateGameBinding:()=>()=>null,
   location:{origin:'https://bathoangluc.online',pathname:'/play/'},
   performance:{getEntriesByName:()=>[{}]},setInterval:f=>{tick=f;return 1;},clearInterval(){},
   window:{addEventListener(){},efUnity:{Module:{}},chrome:{webview:{postMessage:x=>messages.push(x)}}}});
 vm.runInContext(script,ctx);
 ctx.BhlCharacterPreset.install('test_001');tick();
 assert.equal(messages.length,1);assert.match(messages[0],/^BHL_PRESET\|ERROR\|/);
});
