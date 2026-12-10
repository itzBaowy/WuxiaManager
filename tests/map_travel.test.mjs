import { test } from 'node:test';
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import vm from 'node:vm';

const source=readFileSync(new URL('../src/map_travel.js',import.meta.url),'utf8');
function fixture() {
  const heap=new ArrayBuffer(512), words=new Uint32Array(heap), chars=new Uint16Array(heap);
  const name='Thanh Khê Thôn';
  words[4]=32; words[8]=64; words[16]=2;
  const label=120;
  words[(label+8)/4]=name.length;
  chars.set([...name].map(c=>c.charCodeAt(0)),(label+12)/2);
  const sent=[];
  const m={HEAPU32:words,HEAPU16:chars,dynCall_iii(slot,map){assert.equal(map,0);return label;},
    dynCall_iiiiii(...args){sent.push(args);return 1;}};
  const context={bhlCreateGameBinding:()=>()=>({slots:{name:1,travel:2},offsets:{session:0,save:0,phase:0}}),
    bhlAreaView:()=>'READY',window:{efUnity:{Module:m}},BhlGameRuntime:{findApp:()=>16}};
  vm.runInNewContext(source,context);
  return {run:context.bhlMapTravel,sent,words,name,m};
}
test('each map click calls normal travel with the chosen map and zero-based shard',()=>{
  const f=fixture();
  for(const shard of [1,50,1]) assert.equal(f.run(0,f.name,shard),'HANDLED');
  assert.deepEqual(f.sent,[[2,32,0,0,1,0],[2,32,0,49,1,0],[2,32,0,0,1,0]]);
});
test('travel validates the destination and world and propagates client rejection',()=>{
  const f=fixture();
  assert.equal(f.run(0,'Liệt Dương Sa Mạc',1),'INCOMPATIBLE');
  assert.equal(f.run(0,f.name,0),'MISSING');
  f.words[16]=0;assert.equal(f.run(0,f.name,1),'NOT_WORLD');
  assert.equal(f.sent.length,0);
  f.words[16]=2;f.m.dynCall_iiiiii=()=>0;assert.equal(f.run(0,f.name,1),'BLOCKED');
});
