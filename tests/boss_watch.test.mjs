import {test} from 'node:test';
import assert from 'node:assert/strict';
import {readFileSync} from 'node:fs';
import vm from 'node:vm';
const source=readFileSync(new URL('../src/boss_watch.js',import.meta.url),'utf8');
function card(){
  let t=1000, ready=true, opened=false, blocked=false, moveOk=true;
  const bytes=new Uint8Array(2048), words=new Uint32Array(bytes.buffer);
  const put=(p,val)=>{words[p/4]=val;};
  const area={offsets:{session:8,save:8,phase:8,rows:52,size:12,items:8,capacity:12,data:16,shard:8},
    slots:{current:'current',open:'open'}};
  const o={map:24,changing:28,mapId:8,mapView:8,mineView:16,on:12,peek:50,stamp:56,boss:26,closed:24};
  const s={now:'now',mine:'mine',ask:'ask',room:'room',block:'block',move:'move',byName:'byName'};
  put(64+8,128);put(128+8,192);put(192+8,2);put(192+24,256);put(256+8,2);
  const view=320,list=448,arr=544,rows=[640,704,768],requests=[],moves=[];
  put(view+8,2);bytes[view+12]=1;put(view+52,list);put(list+8,arr);put(list+12,rows.length);
  put(arr+12,rows.length);rows.forEach((row,i)=>{put(arr+16+i*4,row);put(row+8,i);});
  const module={HEAPU8:bytes,HEAPU32:words,
    dynCall_iiiii:(slot,session,map,boss)=>{assert.equal(slot,'byName');assert.equal(session,128);moves.push([map,boss]);return moveOk;},
    dynCall_ii:()=>opened?1024:0,dynCall_iii:slot=>slot==='now'?view:slot==='mine'?words[(view+16)/4]:opened,
    dynCall_vii:slot=>{assert.equal(slot,'ask');requests.push(t);},
    dynCall_iiii:(slot,session,arg)=>{assert.equal(session,128);
      if(slot==='room')return true;
      if(slot==='block'){put(1100+8,blocked?3:0);return 1100;}
      assert.equal(slot,'move');moves.push(arg);return moveOk;}};
  const ctx={Date:{now:()=>t},window:{efUnity:{Module:module}},bhlAreaView:()=>ready?'READY':'NOT_WORLD',
    bhlAreaBinding:()=>area,bhlCreateGameBinding:()=>()=>({slots:s,offsets:o}),BhlGameRuntime:{findApp:()=>64}};
  vm.runInNewContext(source,ctx);
  const api=ctx.BhlBossWatch;
  return {api,window:ctx.window,requests,moves,bytes,rows,view,put,world:v=>ready=v,open:v=>opened=v,block:v=>blocked=v,moveResult:v=>moveOk=v,
    mark:(i,v=1)=>bytes[rows[i]+26]=v,advance:n=>t+=n,
    fresh:()=>{t+=100;put(view+56,t);return api.poll();}};
}
test('only a fresh skull triggers a move, and arrival is separately confirmed',()=>{
  const c=card();c.mark(2);assert.equal(c.api.poll(),'');assert.equal(c.api.poll(),'');
  assert.equal(c.fresh(),'FOUND|2|3');assert.equal(c.api.enter(),'SENT|2|3');
  assert.deepEqual(c.moves,[2]);assert.equal(c.api.enter(),'STALE');
  c.advance(15000);c.api.poll();assert.equal(c.fresh(),'SENT|2|3');assert.deepEqual(c.moves,[2]);
  c.advance(15000);c.put(c.view+16,2);c.api.poll();assert.equal(c.fresh(),'HERE|2|3');
});
test('stale snapshots, events alone, combat, closed shards and map changes do not trigger a move',()=>{
  const c=card();c.api.poll();c.advance(9000);assert.equal(c.api.poll(),'STALE');
  c.advance(15000);c.bytes[c.rows[1]+27]=1;c.api.poll();assert.equal(c.fresh(),'CLEAR');
  c.advance(15000);c.mark(1);c.block(true);c.api.poll();assert.equal(c.fresh(),'BLOCKED|2|2');
  c.advance(15000);c.block(false);c.bytes[c.rows[1]+24]=1;c.api.poll();assert.equal(c.fresh(),'BLOCKED|2|2');
  c.advance(15000);c.bytes[c.rows[1]+24]=0;c.api.poll();assert.equal(c.fresh(),'FOUND|2|2');c.put(256+8,14);
  assert.equal(c.api.enter(),'STALE');assert.deepEqual(c.moves,[]);
});
test('turning off, a disappearing marker, opening a picker or leaving the world cancels selection',()=>{
  for(const action of ['reset','unmark','open','leave']){
    const c=card();c.mark(1);c.api.poll();assert.equal(c.fresh(),'FOUND|2|2');
    if(action==='reset')c.api.reset();if(action==='unmark')c.mark(1,0);
    if(action==='open')c.open(true);if(action==='leave')c.world(false);
    assert.equal(c.api.enter(),action==='open'?'BUSY':'STALE');assert.deepEqual(c.moves,[]);
  }
});
test('incoming picker updates are handled before the next refresh; an already marked current area wins',()=>{
  const c=card();c.api.poll();assert.equal(c.fresh(),'CLEAR');
  c.mark(2);c.advance(1000);assert.equal(c.fresh(),'FOUND|2|3');
  c.mark(0);assert.equal(c.fresh(),'HERE|2|1');
  assert.equal(c.api.enter(),'STALE');assert.equal(c.requests.length,1);assert.deepEqual(c.moves,[]);
});
test('a changed but incomplete board times out and a later valid response recovers',()=>{
  const c=card();c.mark(1);c.api.poll();c.bytes[c.view+50]=1;assert.equal(c.fresh(),'');
  c.advance(8500);assert.equal(c.api.poll(),'STALE');c.advance(8000);c.api.poll();
  assert.equal(c.requests.length,2);c.bytes[c.view+50]=0;assert.equal(c.fresh(),'FOUND|2|2');
});
test('group follower can act before its own skull update, once, only on the matching map',()=>{
  const c=card();
  assert.equal(c.api.follow(9,3),'OTHER');
  assert.equal(c.api.follow(2,51),'STALE');
  c.put(c.view+52,0);c.open(true);
  assert.equal(c.api.follow(2,3),'SENT|2|3');
  assert.equal(c.api.follow(2,3),'SENT|2|3');assert.deepEqual(c.moves,[2]);
  c.put(c.view+16,2);assert.equal(c.api.follow(2,3),'HERE|2|3');
  c.world(false);assert.equal(c.api.follow(2,2),'OTHER');assert.deepEqual(c.moves,[2]);
});

test('client rejection is reported and a new group wave can request the same shard immediately',()=>{
  const c=card();c.moveResult(false);assert.equal(c.api.follow(2,2,1),'BLOCKED|2|2');
  c.moveResult(true);assert.equal(c.api.follow(2,2,1),'SENT|2|2');
  assert.equal(c.api.follow(2,2,1),'SENT|2|2');assert.deepEqual(c.moves,[1,1]);
  assert.equal(c.api.follow(2,2,2),'SENT|2|2');assert.deepEqual(c.moves,[1,1,1]);
});

test('named destination uses the exact boss type once per wave, independent of the triggering shard',()=>{
  for(const type of [950,952,963]){
    const c=card();
    assert.equal(c.api.follow(2,1,12,type),'NAMED|2|1');
    assert.equal(c.api.follow(2,1,12,type),'NAMED|2|1');
    assert.deepEqual(c.moves,[[2,type]]);
    assert.equal(c.api.follow(2,1,13,-1),'UNSUPPORTED');
    assert.equal(c.api.follow(9,1,14,type),'OTHER');
    assert.equal(c.moves.length,1);
  }
});

test('VIP skulls cannot trigger the local watcher or a queued boss command',()=>{
  const c=card();
  c.put(c.rows[1]+8,30);c.put(c.rows[2]+8,39);
  c.mark(1);c.mark(2);c.api.poll();
  assert.equal(c.fresh(),'CLEAR');
  for(const area of [31,40])for(const bossType of [0,950,952,963])
    assert.equal(c.api.follow(2,area,1,bossType),'BLOCKED');
  assert.deepEqual(c.moves,[]);
  c.put(c.rows[2]+8,40);
  assert.equal(c.fresh(),'FOUND|2|41');
  assert.equal(c.api.enter(),'SENT|2|41');
});

test('selected boss on a second map is passed to the game with its own type ID',()=>{
  const c=card();
  c.put(256+8,9);
  assert.equal(c.api.follow(9,41,17,1252),'NAMED|9|41');
  assert.deepEqual(c.moves,[[9,1252]]);
  assert.equal(c.api.follow(2,41,18,952),'OTHER');
  assert.equal(c.api.follow(9,31,19,1252),'BLOCKED');
  assert.equal(c.moves.length,1);
});
