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
const base=asm.memory.buffer.byteLength;
asm.memory.grow(Math.ceil(meta.length/65536));
const m={asm,HEAPU8:new Uint8Array(asm.memory.buffer),HEAPU32:new Uint32Array(asm.memory.buffer)};
m.HEAPU8.set(meta,base);
const context=vm.createContext({});
vm.runInContext(readFileSync(new URL('../src/area_binding.js',import.meta.url),'utf8'),context);
vm.runInContext(readFileSync(new URL('../src/character_preset.js',import.meta.url),'utf8'),context);
const preset=context.BhlCharacterPreset.bind(m);
assert.ok(preset,'Failed to resolve the character settings');
console.log('Resolved settings',Object.keys(preset.slots).length,JSON.stringify(preset.offsets));
const result=context.bhlAreaBinding(m);
assert.ok(result,'Failed to resolve game picker');
assert.equal(context.bhlAreaBinding(m),result);
console.log(JSON.stringify(result));
m.HEAPU32[base/4]=0;
assert.equal(context.bhlAreaBinding({...m}),null,'Absent metadata must not trigger speculative calls');
