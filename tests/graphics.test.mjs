import {test} from 'node:test';
import assert from 'node:assert/strict';
import {readFile} from 'node:fs/promises';
import vm from 'node:vm';
const source=await readFile(new URL('../src/builds.js',import.meta.url),'utf8')+'\n'+await readFile(new URL('../src/graphics.js',import.meta.url),'utf8');
const context=vm.createContext({TextDecoder,TextEncoder,Uint8Array,DataView});
vm.runInContext(source,context);
const gfx=context.BhlGraphics;
const baseline=new Uint8Array(await readFile(new URL('fixtures/playerprefs-baseline.bin',import.meta.url)));
const selected=new Uint8Array(await readFile(new URL('fixtures/playerprefs-selected.bin',import.meta.url)));
const integer=r=>new DataView(r.value.buffer,r.value.byteOffset,4).getInt32(0,true);

test('round-trips two redacted files actually written by Unity, including UI-selected integer tags',()=>{
  for(const bytes of [baseline,selected]) assert.deepEqual(gfx.encode(gfx.decode(bytes)),bytes);
  const rows=gfx.decode(selected);
  for(const [key,value] of Object.entries(gfx.config.values)) {
    const row=rows.find(r=>r.name===key);assert.equal(row.type,254);assert.equal(integer(row),value);
  }
});
test('adds only the requested three keys and preserves opaque values from an existing profile',()=>{
  const before=gfx.decode(baseline),after=gfx.decode(gfx.patch(baseline));
  assert.equal(after.length,before.length+3);
  for(const row of before) assert.deepEqual(after.find(r=>r.name===row.name),row);
  assert.deepEqual(gfx.patch(gfx.patch(baseline)),gfx.patch(baseline));
});
test('overwrites opposite graphics choices and creates valid defaults for a new profile',()=>{
  const opposite={'ef.gfx.light':0,'ef.gfx.weather':2,'ef.gfx.weather_flash':1};
  const result=gfx.patch(gfx.patch(selected,opposite));
  const rows=gfx.decode(result);
  for(const [key,value] of Object.entries(gfx.config.values)) assert.equal(integer(rows.find(r=>r.name===key)),value);
  assert.equal(gfx.decode(gfx.patch(null)).length,3);
});
test('rejects changed format, truncation, duplicate keys and unmeasured encodings without modifying input',()=>{
  const original=baseline.slice();
  const bad=baseline.slice();bad[0]^=1;
  assert.throws(()=>gfx.patch(bad));
  assert.throws(()=>gfx.patch(baseline.slice(0,-1)));
  const long=baseline.slice();long[16]=128;assert.throws(()=>gfx.patch(long));
  const rows=gfx.decode(baseline);assert.throws(()=>gfx.decode(gfx.encode([...rows,rows[0]])));
  const unsupported=selected.slice();const key=Buffer.from('ef.gfx.light');
  const at=Buffer.from(unsupported).indexOf(key)+key.length;unsupported[at]=255;
  assert.throws(()=>gfx.patch(unsupported));
  assert.deepEqual(baseline,original);
});
test('preserves empty string values at the end of the file',()=>{
  const rows=gfx.decode(baseline);rows.at(-1).value=new Uint8Array();rows.at(-1).type=0;
  const bytes=gfx.encode(rows);assert.deepEqual(gfx.encode(gfx.decode(bytes)),bytes);
});
test('rejects the game page and other origins before opening storage',async()=>{
  for(const location of [{origin:'https://example.com',pathname:'/'},{origin:'https://bathoangluc.online',pathname:'/play/'}]){
    context.location=location;await assert.rejects(gfx.apply());
  }
});
test('does not write settings for unknown builds; fetch and malformed-build errors still fail clearly',async()=>{
  context.location={origin:'https://bathoangluc.online',pathname:'/'};
  context.fetch=async()=>({ok:false});await assert.rejects(gfx.apply());
  context.fetch=async()=>({ok:true,text:async()=> 'var build = "000000000000";'});
  context.indexedDB={open:()=>{throw new Error('Must not open storage for unknown build');}};
  const result=await gfx.apply();assert.equal(result.applied,false);assert.equal(result.build,'000000000000');
  context.fetch=async()=>({ok:true,text:async()=> 'no build declaration'});await assert.rejects(gfx.apply(),/mã build/);
});
test('both verified game builds pass the compatibility check before opening storage',async()=>{
  context.location={origin:'https://bathoangluc.online',pathname:'/'};
  for(const build of ['6498aff26632','4efa55dc6779']){
    context.fetch=async()=>({ok:true,text:async()=>`var build = "${build}";`});
    context.indexedDB={open:()=>{throw new Error('REACHED_VERIFIED_STORAGE');}};
    await assert.rejects(gfx.apply(),/REACHED_VERIFIED_STORAGE/);
  }
});
test('full login preset writes typed display and auto options only for this account',()=>{
 const str=(name,text)=>({name,key:new TextEncoder().encode(name),value:new TextEncoder().encode(text),type:text.length});
 const base=[...gfx.decode(baseline),str('ui.chon_nv.last.alpha','17'),str('acc.alpha.opt.autorevivesec.9','300'),
   str('acc.beta.opt.autohpat','80'),str('acc.alpha.opt.pillq17','55')];
 const before=gfx.encode(base);
 const alpha=gfx.settingsFor('alpha',base);
 const first=gfx.applyValues(base,alpha), rows=gfx.decode(first);
 for(const [name,value] of Object.entries({...alpha})){
   const r=rows.find(x=>x.name===name);assert.equal(r.type===254?integer(r):new TextDecoder().decode(r.value),value);
 }
 assert.equal(alpha['acc.alpha.opt.autorevivesec.17'],'5');assert.equal(alpha['acc.alpha.opt.autorevivesec.9'],'5');
 assert.equal(alpha['acc.alpha.opt.autorevivesec.1'],undefined);
 assert.equal(alpha['acc.alpha.opt.hidetrucco'],'1');assert.equal(alpha['acc.alpha.opt.maptab'],undefined);
 assert.equal(alpha['acc.beta.opt.autohpat'],undefined);assert.equal(alpha['acc.alpha.opt.pillq17'],undefined);
 assert.deepEqual(rows.find(r=>r.name==='acc.beta.opt.autohpat').value,base.at(-2).value);
 assert.deepEqual(rows.find(r=>r.name==='acc.alpha.opt.pillq17').value,base.at(-1).value);
 assert.deepEqual(gfx.encode(base),before);assert.deepEqual(gfx.applyValues(rows,gfx.settingsFor('alpha',rows)),first);
 const beta=gfx.settingsFor('beta',[]);assert.equal(beta['acc.beta.opt.autohpat'],'50');assert.equal(beta['acc.alpha.opt.autohpat'],undefined);
});
