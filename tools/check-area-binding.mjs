// Offline check using the matching public Unity WASM and IL2CPP metadata.
import {readFileSync} from 'node:fs';
import assert from 'node:assert/strict';
import vm from 'node:vm';

const [wasmFile,metadataFile]=process.argv.slice(2);
if(!wasmFile||!metadataFile)throw Error('Usage: node tools/check-area-binding.mjs Web.wasm global-metadata.dat');
const wasm=new WebAssembly.Module(readFileSync(wasmFile)), imports={};
for(const entry of WebAssembly.Module.imports(wasm)){
  assert.equal(entry.kind,'function');
  (imports[entry.module]??={})[entry.name]=()=>{throw Error('Unexpected runtime call during lookup');};
}
const {exports:asm}=new WebAssembly.Instance(wasm,imports),meta=readFileSync(metadataFile);
const memories=Object.values(asm).filter(value=>value instanceof WebAssembly.Memory);
assert.equal(memories.length,1);
const [memory]=memories,base=memory.buffer.byteLength;
memory.grow(Math.ceil(meta.length/65536));
const m={asm,HEAPU8:new Uint8Array(memory.buffer),HEAPU32:new Uint32Array(memory.buffer)};
m.HEAPU8.set(meta,base);
const context=vm.createContext({WebAssembly});
vm.runInContext(readFileSync(new URL('../src/area_binding.js',import.meta.url),'utf8'),context);
vm.runInContext(readFileSync(new URL('../src/character_preset.js',import.meta.url),'utf8'),context);
const preset=context.BhlCharacterPreset.bind(m);
assert.ok(preset,'Failed to resolve the character settings');
console.log('Resolved settings',Object.keys(preset.slots).length,JSON.stringify(preset.offsets));
const result=context.bhlAreaBinding(m);
assert.ok(result,'Failed to resolve game picker');
assert.equal(context.bhlAreaBinding(m),result);
console.log(JSON.stringify(result));
// Capture the actual feature specifications without invoking game methods offline.
const create=context.bhlCreateGameBinding,found=new Set();
context.bhlCreateGameBinding=spec=>{
  const bind=create(spec),resolved=bind(m);
  assert.ok(resolved,'Failed to bind '+spec.map(entry=>entry[2]).join(', '));
  for(const slot of Object.keys(resolved.slots))found.add(slot);
  return bind;
};
for(const src of ['map_travel','bag_tracker']){
  vm.runInContext(readFileSync(new URL('../src/'+src+'.js',import.meta.url),'utf8'),context);
}
context.createBhlBagTracker(()=>{});
for(const key of ['travel','graph','label','getItem'])assert.ok(found.has(key),key);
console.log('Resolved travel, map catalog, item catalog and bag');
m.HEAPU32[base/4]=0;
assert.equal(context.bhlAreaBinding({...m}),null,'Absent metadata must not trigger speculative calls');
