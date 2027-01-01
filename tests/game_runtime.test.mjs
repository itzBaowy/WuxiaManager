import {test} from 'node:test';
import assert from 'node:assert/strict';
import vm from 'node:vm';
import {readFileSync} from 'node:fs';

const ctx=vm.createContext({TextEncoder});
vm.runInContext(readFileSync(new URL('../src/game_runtime.js',import.meta.url),'utf8'),ctx);
const runtime=ctx.BhlGameRuntime;

function fixture(){
  const heap=new Uint8Array(1024),words=new Uint32Array(heap.buffer);
  const m={asm:{},HEAPU8:heap,HEAPU32:words,restored:0,
    ccall(name,kind,types,args){
      assert.equal(types[0],'array');
      heap.set(args[0],64);
      this['_'+name](64);
      this.restored++;
    },
    dynCall_iii(slot,p,info){
      assert.deepEqual([slot,p,info],[1,64,0]);
      assert.equal(new TextDecoder().decode(heap.subarray(p,heap.indexOf(0,p))),
        'Emberfall.Boot.EmberfallApp, Emberfall.Boot');
      return 128;
    },
    dynCall_iiii(...args){assert.deepEqual(args,[2,128,0,0]);return 160;},
    dynCall_iiiii(...args){assert.deepEqual(args,[3,160,0,0,0]);return 256;}
  };
  words[67]=1;words[68]=512;
  return m;
}
const slots={text:1,typeChecked:2,findAll:3};
test('minified Unity builds use the available Type and Object overloads',()=>{
  const m=fixture();
  assert.equal(runtime.findApp(m,slots),512);
  for(const count of [0,2]){
    m.HEAPU32[67]=count;
    assert.equal(runtime.findApp(m,slots),0);
  }
  assert.equal(m.restored,3);
  assert.equal('_bhlScratch' in m,false);
});
test('scratch callback restores the stack before propagating a game error',()=>{
  const m=fixture();
  m.dynCall_iii=()=>{throw Error('failed lookup');};
  assert.throws(()=>runtime.findApp(m,slots),/failed lookup/);
  assert.equal(m.restored,1);
  assert.equal('_bhlScratch' in m,false);
  runtime.withBytes(m,new Uint8Array([1,0]),p=>assert.deepEqual([...m.HEAPU8.slice(p,p+2)],[1,0]));
  assert.equal(m.restored,2);
});
test('an occupied scratch name cannot be replaced',()=>{
  const m=fixture(),original=()=>{};
  m._bhlScratch=original;
  assert.throws(()=>runtime.findApp(m,slots),/stack unavailable/);
  assert.equal(m._bhlScratch,original);
});
