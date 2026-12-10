import assert from 'node:assert/strict';
import {test} from 'node:test';
import vm from 'node:vm';
import {readFileSync} from 'node:fs';
import {once} from 'node:events';
import {WebSocketServer} from 'ws';

const source=readFileSync(new URL('../src/boss_socket.js',import.meta.url),'utf8');
const frame=(flags=4,boardFlags=1)=>Uint8Array.of(
  170,4,boardFlags,0,8,20,0,0,0,0,0,0,0,0,0,0,4,1,6,0,0,0,flags);
function setup(){
  const ctx={Uint8Array,ArrayBuffer,Blob,setInterval,clearInterval};
  vm.runInNewContext(source,ctx);
  const sent=[],bridge=ctx.createBhlBossSocket(msg=>sent.push(msg),()=>{});
  const socket=new EventTarget();
  bridge.attach(socket);bridge.configure(2,17);
  return {decode:ctx.bhlDecodeBossBoard,socket,bridge,sent};
}
const deliver=(s,data)=>s.dispatchEvent(new MessageEvent('message',{data}));
test('current sparse shard snapshot publishes in the same message callback, event and peek are distinct',()=>{
  const {socket,bridge,sent}=setup();try{
    deliver(socket,frame(4,17));assert.deepEqual(sent,[]);
    deliver(socket,frame(8));deliver(socket,frame(12).buffer);
    assert.deepEqual(sent,['BHL_BOSS_BOARD|17|2|0|8','BHL_BOSS_BOARD|17|2|8|8']);
    bridge.configure(14,18);deliver(socket,frame());bridge.configure(-1,0);
    deliver(socket,frame());assert.equal(sent.length,2);
  }finally{bridge.dispose();}
});
test('truncation, trailing bytes, a malformed count and unsupported flags cannot produce a board',()=>{
  const {decode,bridge}=setup();try{
    const b=frame();for(let n=0;n<b.length;n++)assert.equal(decode(b.slice(0,n)),null);
    assert.equal(decode(Uint8Array.of(...b,0)),null);assert.equal(decode(frame(16)),null);
    const bad=b.slice();bad[17]=65;assert.equal(decode(bad),null);
    const event=b.slice();event[0]=169;assert.equal(decode(event),null);
    const wide=b.slice();wide[18]=98;assert.equal(decode(wide).mask,1n<<49n);
  }finally{bridge.dispose();}
});
test('socket replacement, delayed Blob conversion and disabled state discard obsolete snapshots',async()=>{
  const {bridge,socket,sent}=setup();try{
    deliver(socket,new Blob([frame()]));deliver(socket,frame(0));
    await new Promise(r=>setImmediate(r));assert.deepEqual(sent,['BHL_BOSS_BOARD|17|2|0|0']);
    const second=new EventTarget();deliver(socket,new Blob([frame()]));bridge.attach(second);
    deliver(socket,frame());await new Promise(r=>setImmediate(r));assert.equal(sent.length,1);
    deliver(second,frame());assert.equal(sent.length,2);
    deliver(second,new Blob([frame()]));bridge.configure(-1,0);
    await new Promise(r=>setImmediate(r));assert.equal(sent.length,2);
  }finally{bridge.dispose();}
});
test('real loopback WebSocket forwards the binary server event without any frame callback or timer tick',async()=>{
  const server=new WebSocketServer({host:'127.0.0.1',port:0});
  const {bridge,sent}=setup();let client;
  try{
    await once(server,'listening');const connected=once(server,'connection');
    client=new WebSocket('ws://127.0.0.1:'+server.address().port);
    client.binaryType='arraybuffer';bridge.attach(client);
    const [peer]=await connected;await once(client,'open');
    const arrived=once(client,'message');peer.send(Uint8Array.of(222,2,82,frame().length*2,...frame()));await arrived;
    assert.deepEqual(sent,['BHL_BOSS_BOARD|17|2|8|0']);
  }finally{bridge.dispose();client?.close();for(const peer of server.clients)peer.terminate();server.close();}
});

test('batch boundaries prevent a skull inside unrelated data or a truncated batch from publishing',()=>{
  const {bridge,sent,socket}=setup();
  try{
    const b=frame();
    deliver(socket,Uint8Array.of(222,(b.length+1)*2,82,...b));
    deliver(socket,Uint8Array.of(222,b.length*2,...b,65));
    assert.deepEqual(sent,[]);
    deliver(socket,Uint8Array.of(222,2,82,b.length*2,...b));
    assert.deepEqual(sent,['BHL_BOSS_BOARD|17|2|8|0']);
  }finally{bridge.dispose();}
});
