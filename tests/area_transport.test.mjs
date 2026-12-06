import {test} from 'node:test';
import assert from 'node:assert/strict';
import {readFile} from 'node:fs/promises';
import vm from 'node:vm';
const source=await readFile(new URL('../src/area_transport.js',import.meta.url),'utf8');
function setup(){
  const frames=[];let now=100000,world='READY|1024|640';
  class Socket{constructor(url){this.url=url;this.readyState=1;}send(data){frames.push(Array.from(data));}}
  const ctx=vm.createContext({URL,Uint8Array,ArrayBuffer,Date});vm.runInContext(source,ctx);
  const transport=ctx.createBhlAreaTransport(Socket,()=>world,{clock:()=>now});
  const socket=new Socket('wss://bathoangluc.online/ws');
  socket.send(new Uint8Array([0x0F,1]));frames.length=0;
  return {transport,socket,Socket,frames,time:n=>now=n,state:s=>world=s};
}
test('encoder matches measured old/new build frames and rejects invalid areas',()=>{
  const {transport:t}=setup();
  for(const [n,hex] of [[7,'15c00202020c'],[8,'15c00202020e'],[9,'15c002020210'],[16,'15c00202021e'],[17,'15c002020220'],[50,'15c002020262']])assert.equal(Buffer.from(t.encode(n)).toString('hex'),hex);
  for(const n of [0,51,-1,1.5,'17',NaN])assert.throws(()=>t.encode(n));
});

test('installed transport sends on an unknown build and without a build parser, retaining cooldown',async()=>{
  const frames=[];
  class Socket{constructor(){this.url='wss://bathoangluc.online/ws';this.readyState=1;}send(data){frames.push(Array.from(data));}}
  const ctx=vm.createContext({URL,Uint8Array,ArrayBuffer,Date,WebSocket:Socket,innerWidth:1024,innerHeight:640,
    location:{origin:'https://bathoangluc.online',pathname:'/play/'},
    document:{hidden:false,scripts:[{textContent:'var build="ffffffffffff";'}],querySelector:()=>({getBoundingClientRect:()=>({left:0,top:0,width:1024,height:640})})},
    performance:{getEntriesByName:()=>[{}]}});
  for(const name of ['builds.js','area.js'])vm.runInContext(await readFile(new URL('../src/'+name,import.meta.url),'utf8'),ctx);
  vm.runInContext(source,ctx);const socket=new Socket();socket.send(new Uint8Array([15,0]));frames.length=0;
  assert.equal(ctx.BhlBuilds.supports('area','ffffffffffff'),false);
  assert.equal(ctx.BhlAreaTransport.change(7),'SENT');
  assert.deepEqual(frames,[[21,192,2,2,2,12]]);
  assert.equal(ctx.BhlAreaTransport.change(50),'COOLDOWN');assert.equal(frames.length,1);
  ctx.BhlBuilds=undefined;ctx.document.scripts=[];
  const fresh=ctx.createBhlAreaTransport(Socket,ctx.bhlAreaView);
  socket.send(new Uint8Array([15,0]));frames.length=0;
  assert.equal(fresh.change(8),'SENT');assert.deepEqual(frames,[[21,192,2,2,2,14]]);
});
test('uses one existing socket and sends once; immediate retry is blocked',()=>{
  const s=setup();assert.equal(s.transport.change(17,'build'),'SENT');
  assert.deepEqual(s.frames,[[21,192,2,2,2,32]]);
  assert.equal(s.transport.change(18,'build'),'COOLDOWN');assert.equal(s.frames.length,1);
  s.time(160001);assert.equal(s.transport.change(18,'build'),'SENT');
});
test('wrong world, closed sockets and ambiguous sessions do not transmit',()=>{
  const s=setup();s.state('NOT_WORLD');assert.equal(s.transport.change(17),'NOT_WORLD');assert.equal(s.frames.length,0);
  s.state('READY|1024|640');s.socket.readyState=3;assert.equal(s.transport.change(17,'build'),'NO_SOCKET');
  s.socket.readyState=1;const other=new s.Socket('wss://bathoangluc.online/ws');other.send(new Uint8Array([15,1]));s.frames.length=0;
  assert.equal(s.transport.change(17,'build'),'AMBIGUOUS_SOCKET');assert.equal(s.frames.length,0);
});
test('observes normal UI area sends for cooldown while leaving all frames unchanged',()=>{
  const s=setup();const packet=s.transport.encode(50);s.socket.send(packet);
  assert.deepEqual(s.frames[0],Array.from(packet));assert.equal(s.transport.change(17,'build'),'COOLDOWN');
  assert.equal(s.transport.stats().lastArea,50);
  assert.equal(s.transport.stats().lastUiPacketHex,'15C002020262');
  s.time(160001);assert.equal(s.transport.change(17,'build'),'SENT');
  assert.equal(s.transport.stats().lastUiPacketHex,'15C002020262'); // Direct sends cannot masquerade as UI observations.
});
