import {test} from 'node:test';
import assert from 'node:assert/strict';
import {readFile} from 'node:fs/promises';
import vm from 'node:vm';

const source=await readFile(new URL('../src/area_transport.js',import.meta.url),'utf8');

test('game owns consecutive sends and passive diagnostics expose only stats',()=>{
  const frames=[];
  class Socket {
    constructor(url){this.url=url;this.readyState=1;}
    send(data){frames.push(data);}
  }
  const ctx=vm.createContext({URL,Uint8Array,ArrayBuffer,WebSocket:Socket});
  vm.runInContext(source,ctx);
  const observer=ctx.BhlAreaTransport;
  assert.deepEqual(Object.keys(observer),['stats']);
  const socket=new Socket('wss://bathoangluc.online/ws');
  const first=Uint8Array.of(21,192,2,2,2,42),second=Uint8Array.of(21,192,2,2,2,44);
  socket.send(first);socket.send(second);
  assert.deepEqual(frames,[first,second]);
  assert.equal(observer.stats().sent,2);
  assert.equal(observer.stats().lastArea,23);
  new Socket('wss://example.com/ws').send(first);
  assert.equal(observer.stats().sent,2);
});
