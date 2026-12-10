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

// Small catalog with sparse IDs and two names that collide only after removing accents.
function namesFixture() {
  const data=new ArrayBuffer(8192);
  const m={HEAP32:new Int32Array(data),HEAPU32:new Uint32Array(data),HEAPU16:new Uint16Array(data),HEAPU8:new Uint8Array(data)};
  const klass=64,sequence=128,iterator=160;
  m.HEAPU8.set(new TextEncoder().encode('<get_GraphMaps>d__40\0'),256);
  m.HEAPU32[(klass+8)/4]=256;
  m.HEAPU32[sequence/4]=m.HEAPU32[iterator/4]=klass;
  const rows=[[0,'Thanh Khê Thôn'],[39,'Vọng Nguyệt Trúc Hồ'],[106,'Đá'],[701,'Đà']];
  const points=rows.map(([id,name],i)=>{
    const info=512+i*32,label=1024+i*128;
    m.HEAP32[(info+8)/4]=id;m.HEAPU32[(label+8)/4]=name.length;
    m.HEAPU16.set([...name].map(c=>c.charCodeAt(0)),(label+12)/2);
    return {id,name,info,label};
  });
  let i,scans=0;const sent=[];
  m.dynCall_ii=()=>{scans++;return sequence;};
  m.dynCall_iii=(slot,arg)=>{
    switch(slot){
      case 'iterator':i=-1;return iterator;
      case 'next':return ++i<points.length;
      case 'current':return points[i].info;
      case 'get':return points.find(row=>row.id===arg).info;
      case 'label':return points.find(row=>row.id===arg).label;
    }
  };
  m.dynCall_vii=()=>{};
  const context={TextDecoder,window:{efUnity:{Module:m}},bhlAreaView:()=>'READY',
    bhlCreateGameBinding:features=>()=>({slots:Object.fromEntries(Object.keys(features[0][3]).map(k=>[k,k]))})};
  vm.runInNewContext(source,context);
  context.bhlMapTravel=(...args)=>{sent.push(args);return 'HANDLED';};
  return {run:context.bhlMapTravelByName,lookup:context.bhlLookupMap,sent,scans:()=>scans};
}
test('typed map names resolve per client including map zero and sparse IDs',()=>{
  const f=namesFixture();
  assert.equal(f.run('  VONG   nguyEt truc ho ',2),'HANDLED|39');
  assert.equal(f.run('thanh khe thon',1),'HANDLED|0');
  assert.equal(f.run('Đà'.normalize('NFD'),12),'HANDLED|701');
  assert.deepEqual(f.sent,[[39,'Vọng Nguyệt Trúc Hồ',2],[0,'Thanh Khê Thôn',1],[701,'Đà',12]]);
  assert.equal(f.scans(),1);
});
test('ambiguous, partial and unknown names do not send travel',()=>{
  const f=namesFixture();
  assert.equal(f.run('da',1),'MAP_AMBIGUOUS');
  assert.equal(f.run('Nguyệt',1),'MAP_UNKNOWN');
  assert.equal(f.run('   ',1),'MAP_UNKNOWN');
  assert.deepEqual(f.sent,[]);
});
test('looking up a destination does not move the character',()=>{
  const f=namesFixture();
  assert.equal(f.lookup('vong nguyet truc ho'),'FOUND|39|Vọng Nguyệt Trúc Hồ');
  assert.equal(f.lookup('da'),'MAP_AMBIGUOUS');
  assert.equal(f.lookup('missing'),'MAP_UNKNOWN');
  assert.deepEqual(f.sent,[]);
});
