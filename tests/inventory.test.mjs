import test from 'node:test';
import assert from 'node:assert/strict';
import fs from 'node:fs';
import vm from 'node:vm';
import {JSDOM} from 'jsdom';
const source=fs.readFileSync(new URL('../src/inventory.js',import.meta.url),'utf8');
const ctx=vm.createContext({Uint8Array,ArrayBuffer,DataView,Blob,TextDecoder,URL,Date});vm.runInContext(source,ctx);
const build='4efa55dc6779',enc=new TextEncoder();
const u=n=>{const b=[];do{const x=n%128;n=Math.floor(n/128);b.push(x|(n?128:0));}while(n);return b;};
const v=n=>u(n>=0?n*2:-n*2-1),str=s=>{const b=[...enc.encode(s)];return [...u(b.length),...b];};
const full=(bag,op=68)=>{const fields=Array(76).fill('');fields[14]=bag;return new Uint8Array([op,...(op===68?[...v(1),...v(0),...v(0),...v(22)]:[]),...str(fields.join('|')),...(op===68?[...v(7),...v(1)]:[])]);};
const delta=splices=>new Uint8Array([94,...u(76),...u(splices.length),...splices.flatMap(s=>[...u(s.field??14),...v(s.start),...u(s.remove??0),...u(s.insert.length),...s.insert.flatMap(str)])]);
const plain=x=>JSON.parse(JSON.stringify(x));
test('server record aggregates stacks per item, preserves counts and labels',()=>{
 const r=ctx.createBhlInventory({clock:()=>123,name:id=>id===6910?'Khai Linh Thạch':null});
 assert.equal(r.consume(full('6910*26@34,21100*1@2!b,6910*4@39'),build),true);
 assert.deepEqual(plain(r.snapshot()).items,[{id:6910,count:30,stacks:2,name:'Khai Linh Thạch'},{id:21100,count:1,stacks:1,name:null}]);assert.equal(r.snapshot().stackCount,3);assert.equal(r.snapshot().updatedAt,123);
});
test('delta replaces/splices CSV stacks transactionally; unrelated fields ignored',()=>{
 const r=ctx.createBhlInventory();r.consume(full('6910*26@34,21100*1@2!b'),build);
 assert.equal(r.consume(delta([{start:0,remove:1,insert:['6910*25@34']}]),build),true);assert.equal(r.snapshot().items[0].count,25);
 r.consume(delta([{field:2,start:-1,insert:['unrelated']}]),build);assert.equal(r.snapshot().items[0].count,25);
 r.consume(delta([{start:-1,insert:['6910*9@0']}]),build);assert.equal(r.snapshot().items[0].count,9);
 const before=plain(r.snapshot().items);assert.equal(r.consume(delta([{start:0,remove:1,insert:['6910*8@0']},{start:999,insert:[]}]),build),false);assert.deepEqual(plain(r.snapshot().items),before);assert.equal(r.snapshot().status,'INVALID_DATA');r.consume(full('6910*1@0'),build);r.consume(delta([{start:-1,insert:[]}]),build);assert.equal(r.snapshot().items.length,0);
});
test('malformed/oversized packets fail closed; full record restores valid state',()=>{
 const r=ctx.createBhlInventory();r.consume(full('6910*26@0'),build);
 const good=full('6910*3@0');assert.equal(r.consume(good.slice(0,-1),build),false);assert.equal(r.snapshot().status,'INVALID_DATA');assert.equal(r.snapshot().items[0].count,26);
 assert.equal(r.consume(full('6910*3@0'),build),true);assert.equal(r.snapshot().status,'READY');
 assert.equal(r.consume(full('6910*0@0'),build),false);assert.equal(r.snapshot().items[0].count,3);
 assert.equal(r.consume(new Uint8Array([68,255,255,255,255,255]),build),false);
 assert.equal(r.consume(full('6910*3@0'),'new-build'),false);assert.equal(r.snapshot().status,'UNSUPPORTED_BUILD');assert.equal(r.snapshot().items.length,0);
});
test('no cross-session record/delta and name retries preserve item quantities',()=>{
 let ready=false;const r=ctx.createBhlInventory({name:()=>ready?'Tên đồ':null});
 assert.equal(r.consume(full('6910*26@0',69),build),false);r.consume(full('6910*26@0'),build);ready=true;r.retryNames();assert.equal(r.snapshot().items[0].name,'Tên đồ');assert.equal(r.snapshot().items[0].count,26);r.reset();assert.equal(r.consume(delta([{start:-1,insert:['6910*1@0']}]),build),false);
});
test('normal client catalog lookup validates returned ID and UTF16 string bounds',()=>{
 const heap=new Uint8Array(1024),view=new DataView(heap.buffer),text='Khai Linh Thạch';view.setInt32(108,6910,true);view.setUint32(152,200,true);view.setInt32(208,text.length,true);[...text].forEach((c,i)=>view.setUint16(212+i*2,c.charCodeAt(0),true));
 const module={HEAPU8:heap,dynCall_iii:(method,id,info)=>{assert.equal(method,0x1391);assert.equal(id,6910);assert.equal(info,0);return 100;}};
 assert.equal(ctx.bhlInventoryName(6910,module),text);view.setInt32(108,5,true);assert.throws(()=>ctx.bhlInventoryName(6910,module),/ITEM_POINTER/);
});
test('client query distinguishes current count, zero and unknown without a server request',()=>{
 let now=10;const emitted=[],r=ctx.createBhlInventory({clock:()=>now,changed:s=>emitted.push(s)});
 assert.equal(r.query(5611).count,null);r.consume(full('5611*1@0,5611*2@1'),build);now=20;
 const answer=r.query(5611);assert.equal(answer.count,3);assert.equal(answer.updatedAt,10);assert.equal(answer.queriedAt,20);assert.equal(answer.serverRequestSent,false);assert.equal(r.query(9999).count,0);assert.equal(emitted.at(-1).queriedAt,20);
 r.stale('DISCONNECTED');const old=r.query(5611);assert.equal(old.count,null);assert.equal(old.lastKnownCount,3);assert.throws(()=>r.query(0),/ITEM_ID/);
});
test('network observer leaves outgoing bytes unchanged and rejects stale queued frames',async()=>{
 class Socket extends EventTarget{constructor(url){super();this.url=url;this.sent=[];}send(data){this.sent.push(data);return 42;}}
 const bridge=ctx.installBhlInventory(Socket,{build:()=>build}),s=new Socket('wss://bathoangluc.online/ws'),auth=new Uint8Array([2,1,2]);assert.equal(s.send(auth),42);assert.equal(s.sent[0],auth);
 const event=new Event('message');event.data=full('6910*26@0').buffer;s.dispatchEvent(event);await new Promise(setImmediate);assert.equal(bridge.reader.snapshot().items[0].count,26);bridge.reader.query(6910);assert.equal(s.sent.length,1);
 s.dispatchEvent(new Event('close'));assert.equal(bridge.reader.snapshot().status,'DISCONNECTED');const next=new Socket(s.url);next.send(auth);s.dispatchEvent(event);await new Promise(setImmediate);assert.equal(bridge.reader.snapshot().status,'WAITING');assert.equal(next.sent.length,1);bridge.dispose();
});
test('bag tracker keeps quantities when a name lookup fails and rejects an invalid bag atomically',()=>{
 const bagSource=fs.readFileSync(new URL('../src/bag_tracker.js',import.meta.url),'utf8');
 const fixtureSource=fs.readFileSync(new URL('../src/inventory_fixture.js',import.meta.url),'utf8');
 const reports=[];
 const context=vm.createContext({fixtureCard:'inv_fixture_one',chrome:{webview:{
   postMessage:message=>reports.push(JSON.parse(message.slice('BHL_INVENTORY|'.length)))
 }}});
 vm.runInContext(bagSource+fixtureSource,context);
 const module=context.efUnity.Module,original=module.dynCall_iii;
 // A new tracker starts with an empty name cache. Simulate a catalog lookup failure.
 module.dynCall_iii=(slot,id)=>{if(id===5611)throw Error('Catalog not ready');return original(slot,id);};
 const tracker=context.createBhlBagTracker(snapshot=>reports.push(plain(snapshot)));
 tracker.connect();
 tracker.scan();
 let latest=reports.at(-1);
 assert.equal(latest.status,'READY');
 assert.equal(latest.namesPending,1);
 assert.deepEqual(latest.items.find(i=>i.id===5611),{id:5611,name:null,count:2,bound:0,stacks:1});
 assert.equal(latest.items.find(i=>i.id===7480).bound,1);
 module.dynCall_iii=original;
 tracker.scan();
 latest=reports.at(-1);
 assert.equal(latest.namesPending,0);
 assert.equal(latest.items.find(i=>i.id===5611).name,'Mảnh Sơn Tiêu Hồn Cốt');
 const bag=latest.items;
 const words=module.HEAPU32, list=words[(128+28)/4];
 words[(list+12)/4]=5; // Bag length exceeds the array's actual capacity.
 tracker.scan();
 assert.equal(reports.at(-1).status,'INVALID_DATA');
 assert.deepEqual(reports.at(-1).items,bag);
 words[(list+12)/4]=0;
 words[(list+8)/4]=0;
 tracker.scan();
 assert.equal(reports.at(-1).status,'READY');
 assert.deepEqual(reports.at(-1).items,[]);
});
test('a reopened card awaiting its first snapshot keeps saved inventory out of live totals',()=>{
 const html=fs.readFileSync(new URL('../src/inventory_view.html',import.meta.url),'utf8');
 const dom=new JSDOM(html,{runScripts:'dangerously'}),w=dom.window;
 const card={account:'a',running:true,current:false,raw:JSON.stringify({status:'READY',updatedAt:10,
  items:[{id:5611,name:'Mảnh Sơn Tiêu Hồn Cốt',count:3,stacks:1,bound:1}]})};
 w.bhlInventoryView([card]);
 assert.equal(w.document.getElementById('watchLiveTotal').textContent,'—');
 assert.equal(w.document.getElementById('watchCachedTotal').textContent,'3');
 assert.match(w.document.querySelector('#watchRows tr').cells[2].textContent,/Đang chờ phiên hiện tại/);
 assert.deepEqual([...w.document.querySelector('#rows tr').cells].slice(-2).map(c=>c.textContent),['1','2']);
 w.bhlInventoryView([{...card,current:true}]);
 assert.equal(w.document.getElementById('watchLiveTotal').textContent,'3');
 assert.equal(w.document.getElementById('watchCachedTotal').textContent,'—');
 w.close();
});
test('tracked item updates automatically and separates live, saved, zero and unknown accounts',()=>{
 const html=fs.readFileSync(new URL('../src/inventory_view.html',import.meta.url),'utf8'),dom=new JSDOM(html,{runScripts:'dangerously'}),w=dom.window;
 const card=(account,running,status,count)=>({account,running,raw:JSON.stringify({status,updatedAt:status==='READY'?10:0,items:count===null?[]:[{id:5611,name:'Mảnh Sơn Tiêu Hồn Cốt',count,stacks:1}]})});
 const rows=[card('a',true,'READY',1),card('b',true,'READY',null),card('c',false,'READY',3),card('d',true,'WAITING',null)];w.bhlInventoryView(rows);
 assert.equal(w.document.getElementById('watchLiveTotal').textContent,'1');assert.equal(w.document.getElementById('watchCachedTotal').textContent,'3');assert.deepEqual([...w.document.querySelectorAll('#watchRows tr')].map(r=>r.cells[1].textContent),['1','0','3','—']);
 rows[0]=card('a',true,'READY',4);w.bhlInventoryView(rows);assert.equal(w.document.getElementById('watchLiveTotal').textContent,'4');assert.match(w.document.getElementById('watchTitle').textContent,/5611/);w.close();
});
test('watch controls resolve names, request the client and restore the persisted item',()=>{
 const html=fs.readFileSync(new URL('../src/inventory_view.html',import.meta.url),'utf8'),dom=new JSDOM(html,{runScripts:'dangerously'}),w=dom.window,messages=[];w.chrome={webview:{postMessage:m=>messages.push(m)}};
 w.bhlInventoryView([{account:'a',running:true,raw:JSON.stringify({status:'READY',items:[{id:6910,name:'Khai Linh Thạch',count:26,stacks:1}]})}],6910);
 assert.equal(w.document.getElementById('watchItem').value,'6910');assert.equal(w.document.getElementById('watchLiveTotal').textContent,'26');w.document.getElementById('read').click();assert.equal(messages.at(-1),'BHL_INVENTORY_READ');
 w.document.getElementById('watchItem').value='manh son tieu hon cot';w.document.getElementById('track').click();assert.equal(messages.at(-1),'BHL_INVENTORY_TRACK|5611');assert.equal(w.document.getElementById('watchLiveTotal').textContent,'0');
 w.document.getElementById('watchItem').value='khong tim thay';w.document.getElementById('track').click();assert.match(w.document.getElementById('watchMessage').textContent,/Nhập ID/);assert.equal(messages.length,2);w.close();
});
test('malformed cache shapes do not crash the tracked summary',()=>{
 const html=fs.readFileSync(new URL('../src/inventory_view.html',import.meta.url),'utf8'),dom=new JSDOM(html,{runScripts:'dangerously'}),w=dom.window;assert.doesNotThrow(()=>w.bhlInventoryView([{account:'bad',running:true,raw:'{"status":"INVALID_DATA","items":{}}'}]));assert.equal(w.document.getElementById('watchLiveTotal').textContent,'—');w.bhlInventoryView([{account:'bad',running:true,raw:'{"status":"READY","items":{}}'}]);assert.equal(w.document.getElementById('watchLiveTotal').textContent,'—');w.close();
});
test('inventory view filters quantities by account/name and renders labels as text',()=>{
 const html=fs.readFileSync(new URL('../src/inventory_view.html',import.meta.url),'utf8'),dom=new JSDOM(html,{runScripts:'dangerously'}),w=dom.window;
 w.bhlInventoryView([{account:'card1',running:true,raw:JSON.stringify({status:'READY',items:[{id:6910,name:'Khai Linh Thạch',count:26,stacks:1},{id:1,name:'<img src=x onerror=alert(1)>',count:3,stacks:1}]})},{account:'card2',running:false,raw:JSON.stringify({status:'READY',items:[{id:6910,name:'Khai Linh Thạch',count:4,stacks:1}]})}]);
 const f=w.document.getElementById('filter');f.value='khai linh';f.dispatchEvent(new w.Event('input'));assert.equal(w.document.querySelectorAll('#rows tr').length,2);assert.match(w.document.getElementById('summary').textContent,/30/);
 const a=w.document.getElementById('account');a.value='card2';a.dispatchEvent(new w.Event('change'));assert.equal(w.document.querySelectorAll('#rows tr').length,1);assert.match(w.document.getElementById('states').textContent,/Game đã đóng/);assert.equal(w.document.querySelector('img'),null);a.value='';f.value='dan duoc';w.bhlInventoryView([{account:'card1',running:true,raw:JSON.stringify({items:[null,{id:2,name:'Đan dược',count:5,stacks:1}]})}]);assert.equal(w.document.querySelectorAll('#rows tr').length,1);w.close();
});
