import {test} from 'node:test';
import assert from 'node:assert/strict';
import {readFileSync} from 'node:fs';
import vm from 'node:vm';

const source=readFileSync(new URL('../src/boss_path.js',import.meta.url),'utf8');
const u=value=>{
  const bytes=[];
  let n=BigInt(value);
  do{const b=Number(n&127n);n>>=7n;bytes.push(b+(n?128:0));}while(n);
  return bytes;
};
const v=n=>u(n>=0?n*2:-n*2-1);
const sample={type:1063,map:80,x:58,y:67,entity:900029,hp:250,maxHp:500,shards:1n<<15n};
function encode(rows,{masks=true,flags=0}={}){
  const extras=[
    ...(flags&8?[...new Uint8Array(4),0,...new Uint8Array(8)]:[]),
    ...new Uint8Array(8),
    ...(flags&16?new Uint8Array(8):[]),
    ...(flags&32?[...new Uint8Array(10),0,0,...new Uint8Array(5)]:[]),
    ...(flags&64?[0,0,0,0,...new Uint8Array(4)]:[]),
  ];
  return Uint8Array.of(88,...u(rows.length),...rows.flatMap(r=>[
    ...[r.type,r.map,r.x,r.y,r.entity,r.hp,r.maxHp,1].flatMap(v),
    flags,...new Uint8Array(4),0,0,...extras
  ]),...(masks?rows.flatMap(r=>u(r.shards)):[]));
}
function fixture(){
  const ctx=vm.createContext({});
  vm.runInContext(source,ctx);
  let time=10000,ready=true,supported=true,accept=true;
  const state={session:1,controller:2,map:80,khu:15,width:110,height:90,x:100,y:100,version:0,hasPath:false};
  const calls=[],reports=[];
  const route=ctx.createBhlBossPath({
    context:()=>ready?{...state}:null,supported:()=>supported,clock:()=>time,
    report:(epoch,result)=>reports.push([epoch,result]),
    walk:(_c,x,y)=>{
      calls.push(['walk',x,y]);
      if(!accept)return null;
      state.hasPath=true;
      return ++state.version;
    },
    cancel:()=>{
      calls.push(['cancel']);
      state.hasPath=false;
      state.version++;
    }
  });
  return {ctx,route,state,calls,reports,read:rows=>route.observe(rows,time),advance:ms=>time+=ms,
    disabled:()=>supported=false,blocked:()=>accept=false,leave:()=>ready=false};
}
test('Bosses snapshot decodes measured fields, optional mechanics and the displayed-khu bit',()=>{
  const {ctx}=fixture(),decode=ctx.bhlDecodeBossPositions;
  const rows=[sample,{...sample,x:61,entity:0,shards:1n<<50n},{...sample,type:1024,map:44,x:72,y:22,entity:0,shards:0n}];
  const data=encode(rows,{flags:0x79}),actual=decode(data);
  assert.ok(actual);
  assert.deepEqual(Array.from(actual,row=>({...row})),rows);
  assert.equal(decode(encode(rows,{masks:false}))[0].shards,0n);
  assert.equal(decode(data.slice(0,-1)),null);
  assert.equal(decode(Uint8Array.of(...data,0)),null);
  assert.equal(decode(encode(rows,{flags:128})),null);
  assert.equal(decode(encode([])).length,0);
});
test('route waits for an exact living boss, map and local shard, then verifies arrival',()=>{
  const f=fixture();
  f.read([sample]);assert.deepEqual(f.calls,[]);
  f.route.configure(80,4,1063,true);
  f.read([{...sample,shards:1n<<14n},{...sample,type:1024},{...sample,map:44},
    {...sample,hp:0},{...sample,entity:0},{...sample,x:110}]);
  assert.deepEqual(f.calls,[]);
  f.read([sample,{...sample,entity:2}]);assert.deepEqual(f.reports.at(-1),[4,'AMBIGUOUS']);
  f.read([sample]);f.read([sample]);
  assert.deepEqual(f.calls,[['walk',936,1080]]);
  assert.deepEqual(f.reports.at(-1),[4,'WALKING']);
  Object.assign(f.state,{x:936,y:1080,hasPath:false});f.route.tick();
  assert.deepEqual(f.reports.at(-1),[4,'ARRIVED']);
});
test('changing shard cannot reuse the coordinate frame from the previous shard',()=>{
  const f=fixture(),newShard={...sample,shards:1n<<18n};
  f.route.configure(80,5,1063,true);
  f.read([newShard]);assert.deepEqual(f.calls,[]);
  f.state.khu=18;f.route.tick();assert.deepEqual(f.calls,[]);
  f.read([newShard]);assert.deepEqual(f.calls,[['walk',936,1080]]);
  f.advance(15001);f.route.tick();
  assert.deepEqual(f.calls,[['walk',936,1080],['cancel']]);
});
test('disabling or losing the boss cancels only the path created by Manager',()=>{
  const f=fixture();
  f.route.configure(80,6,1063,true);
  f.read([sample]);
  f.route.configure(80,7,1063,false);
  f.read([sample]);assert.deepEqual(f.calls,[['walk',936,1080],['cancel']]);
  f.route.configure(80,8,1063,true);
  f.read([sample]);f.state.version++;
  f.read([]);assert.deepEqual(f.calls,[['walk',936,1080],['cancel'],['walk',936,1080]]);
});
test('retargets a changed coordinate once, respects manual input and skips VIP or unsupported builds',()=>{
  const f=fixture();
  f.route.configure(80,42,0,true);
  f.read([sample]);
  f.advance(1200);f.read([{...sample,x:59}]);
  assert.deepEqual(f.calls,[['walk',936,1080],['walk',952,1080]]);
  f.state.version++;f.advance(1200);f.read([{...sample,x:62}]);
  assert.deepEqual(f.reports.at(-1),[42,'MANUAL']);
  f.state.khu=32;
  f.read([{...sample,shards:1n<<32n}]);
  f.state.khu=15;f.disabled();f.read([sample]);
  assert.deepEqual(f.calls,[['walk',936,1080],['walk',952,1080]]);
});
test('a blocked route stays in the blocked state and an empty snapshot invalidates it',()=>{
  const f=fixture();
  f.blocked();
  f.route.configure(80,51,1063,true);
  f.read([sample]);f.read([sample]);
  assert.deepEqual(f.calls,[['walk',936,1080]]);
  assert.deepEqual(f.reports.at(-1),[51,'BLOCKED']);
  f.read([]);
  assert.deepEqual(f.reports.at(-1),[51,'WAIT']);
});
