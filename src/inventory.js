/* Measured on 4efa55dc6779. Counts come only from the authenticated server stream.
   Item labels use the client's existing read-only Items.Get lookup. */
globalThis.BhlInventoryConfig=Object.freeze({
  build:'4efa55dc6779',enter:68,record:69,delta:94,bagField:14,
  maxPacket:1048576,maxString:65536,maxFields:256,maxSplices:512,maxEntries:4096,
  itemGet:0x1391,itemId:8,itemName:0x34,stringLength:8,stringData:12,
});
globalThis.createBhlInventory=function createBhlInventory(options={}) {
  const c=BhlInventoryConfig, clock=options.clock||Date.now;
  let raw=null,fieldCount=0,revision=0,updatedAt=0,status='WAITING',items=[],namesPending=0,queriedAt=0;
  class Reader {
    constructor(bytes){if(!(bytes instanceof Uint8Array)||bytes.length>c.maxPacket)throw Error('PACKET_LIMIT');this.b=bytes;this.at=1;}
    u(){let n=0;for(let i=0;i<5;i++){if(this.at>=this.b.length)throw Error('TRUNCATED');const v=this.b[this.at++];if(i===4&&(v&240))throw Error('VARINT');n+=(v&127)*2**(7*i);if(!(v&128))return n;}throw Error('VARINT');}
    v(){const n=this.u();return (n>>>1)^-(n&1);}
    count(max){const n=this.u();if(n>max)throw Error('COUNT_LIMIT');return n;}
    s(){const n=this.count(c.maxString);if(this.at+n>this.b.length)throw Error('TRUNCATED');const s=new TextDecoder('utf-8',{fatal:true}).decode(this.b.subarray(this.at,this.at+n));this.at+=n;return s;}
    end(){if(this.at!==this.b.length)throw Error('TRAILING_BYTES');}
  }
  function stacks(text){
    if(typeof text!=='string'||text.length>c.maxString)throw Error('BAG_LIMIT');
    if(!text)return [];
    const parts=text.split(',');if(parts.length>c.maxEntries)throw Error('BAG_LIMIT');
    return parts.map(entry=>{
      const m=/^([0-9]+)\*([0-9]+)(?:@(-?[0-9]+))?(.*)$/.exec(entry);
      if(!m||/[\x00-\x1f|]/.test(entry)||entry.length>4096||(!m[3]&&m[4]&&!/^![bu]!?$/.test(m[4])))throw Error('BAG_FORMAT');
      const id=Number(m[1]),count=Number(m[2]),cell=m[3]===undefined?-1:Number(m[3]);
      if(!Number.isInteger(id)||id<1||id>2147483647||!Number.isInteger(count)||count<1||count>2147483647||!Number.isInteger(cell)||cell< -1||cell>9999)throw Error('BAG_VALUE');
      return {id,count,cell};
    });
  }
  function publish(){options.changed?.(snapshot());}
  function aggregate(text){
    const entries=stacks(text),map=new Map();
    for(const s of entries){let row=map.get(s.id);if(!row)map.set(s.id,row={id:s.id,count:0,stacks:0,name:null});row.count+=s.count;row.stacks++;if(!Number.isSafeInteger(row.count))throw Error('QUANTITY_OVERFLOW');}
    return [...map.values()].sort((a,b)=>a.id-b.id);
  }
  function labels(){
    namesPending=0;
    for(const row of items){if(!row.name){try{const s=options.name?.(row.id);if(typeof s==='string'&&s.length&&s.length<=512)row.name=s;}catch{}}if(!row.name)namesPending++;}
  }
  function commit(text,n){const next=aggregate(text);raw=text;fieldCount=n;items=next;status='READY';updatedAt=clock();revision++;labels();publish();}
  function reset(next='WAITING'){raw=null;fieldCount=0;items=[];updatedAt=0;queriedAt=0;namesPending=0;status=next;revision++;publish();}
  function stale(reason){status=reason;revision++;publish();}
  function snapshot(){return {schema:1,build:c.build,status,revision,updatedAt,queriedAt,namesPending,source:'server-stream',stackCount:items.reduce((n,i)=>n+i.stacks,0),items:items.map(i=>({...i}))};}
  // A Manager-to-client query; does not claim a new server response.
  function query(id){
    if(!Number.isInteger(id)||id<1||id>2147483647)throw Error('ITEM_ID');
    queriedAt=clock();labels();revision++;publish();
    const row=items.find(i=>i.id===id);
    return {id,status,count:status==='READY'?(row?.count??0):null,lastKnownCount:raw===null?null:(row?.count??0),updatedAt,queriedAt,source:'server-stream',serverRequestSent:false};
  }
  function consume(bytes,build){
    const op=bytes?.[0];if(![c.enter,c.record,c.delta].includes(op))return false;
    if(build!==c.build){reset('UNSUPPORTED_BUILD');return false;}
    try{
      const r=new Reader(bytes);
      if(op===c.enter){for(let i=0;i<4;i++)r.v();const text=r.s();r.v();r.v();r.end();const f=text.split('|');if(f.length<=c.bagField||f.length>c.maxFields)throw Error('FIELD_COUNT');commit(f[c.bagField],f.length);return true;}
      if(op===c.record){if(raw===null)return false;const f=r.s().split('|');r.end();if(f.length<=c.bagField||f.length>c.maxFields)throw Error('FIELD_COUNT');commit(f[c.bagField],f.length);return true;}
      if(raw===null||status!=='READY')return false;
      const n=r.count(c.maxFields),count=r.count(c.maxSplices);if(n!==fieldCount)throw Error('FIELD_COUNT');
      let next=raw,touched=false;
      for(let i=0;i<count;i++){
        const field=r.count(c.maxFields),start=r.v(),remove=r.count(c.maxEntries),add=r.count(c.maxEntries),insert=[];
        if(field>=n)throw Error('FIELD_INDEX');
        for(let j=0;j<add;j++){const value=r.s();if(field===c.bagField)insert.push(value);}
        if(field!==c.bagField)continue;
        touched=true;
        if(start===-1){if(insert.length>1)throw Error('REPLACE_FORMAT');next=insert[0]??'';}
        else {const parts=next?next.split(','):[];if(start<0||start>parts.length||remove>parts.length-start||parts.length-remove+insert.length>c.maxEntries)throw Error('SPLICE_RANGE');parts.splice(start,remove,...insert);next=parts.join(',');}
      }
      r.end();if(touched)commit(next,n);return true;
    }catch(e){stale('INVALID_DATA');options.error?.(e.message);return false;}
  }
  function retryNames(){if(!namesPending)return;const before=namesPending;labels();if(before!==namesPending){revision++;publish();}}
  return Object.freeze({consume,snapshot,reset,stale,retryNames,stacks,query});
};
globalThis.bhlInventoryName=function bhlInventoryName(id,module=globalThis.efUnity?.Module){
  const c=BhlInventoryConfig;if(!module?.HEAPU8||typeof module.dynCall_iii!=='function')return null;
  const p=module.dynCall_iii(c.itemGet,id,0)>>>0,v=new DataView(module.HEAPU8.buffer);
  if(p<8||p+c.itemName+4>v.byteLength||v.getInt32(p+c.itemId,true)!==id)throw Error('ITEM_POINTER');
  const s=v.getUint32(p+c.itemName,true);if(s<8||s+12>v.byteLength)throw Error('NAME_POINTER');
  const n=v.getInt32(s+c.stringLength,true);if(n<1||n>512||s+c.stringData+n*2>v.byteLength)throw Error('NAME_LENGTH');
  let name='';for(let i=0;i<n;i++)name+=String.fromCharCode(v.getUint16(s+c.stringData+i*2,true));return name;
};
globalThis.installBhlInventory=function installBhlInventory(Socket,options){
  const original=Socket.prototype.send,seen=new WeakSet(),listeners=[];let current=null,epoch=0,disposed=false;
  const reader=createBhlInventory(options);
  function allowed(s){try{const u=new URL(s.url);return u.origin==='wss://bathoangluc.online'&&u.pathname==='/ws';}catch{return false;}}
  const hook=function(data){
    if(!disposed&&allowed(this)&&!seen.has(this)){
      seen.add(this);current=this;options.socketOpened?.(this);const token=++epoch;reader.reset();let queue=Promise.resolve();
      const message=e=>{if(options.observeOnly)return;queue=queue.then(async()=>{
        if(disposed||token!==epoch)return;
        const d=e.data;let b;
        if(d instanceof Blob){if(d.size>BhlInventoryConfig.maxPacket)return;b=new Uint8Array(await d.arrayBuffer());}
        else if(d instanceof ArrayBuffer)b=new Uint8Array(d);
        else if(ArrayBuffer.isView(d))b=new Uint8Array(d.buffer,d.byteOffset,d.byteLength);
        if(b&&!disposed&&token===epoch&&[68,69,94].includes(b[0]))reader.consume(b,options.build());
      }).catch(()=>{if(token===epoch)reader.stale('INVALID_DATA');});};
      const close=()=>{if(current===this&&!disposed){epoch++;reader.stale('DISCONNECTED');options.socketClosed?.();}};
      this.addEventListener('message',message);this.addEventListener('close',close);listeners.push([this,message,close]);
    }
    return Reflect.apply(original,this,[data]);
  };
  Socket.prototype.send=hook;
  return Object.freeze({reader,dispose(){disposed=true;epoch++;for(const [s,m,c] of listeners){s.removeEventListener('message',m);s.removeEventListener('close',c);}if(Socket.prototype.send===hook)Socket.prototype.send=original;}});
};
if(typeof window!=='undefined'&&location.origin==='https://bathoangluc.online'&&location.pathname.startsWith('/play/')){
  const tracker=createBhlBagTracker(value=>chrome.webview.postMessage('BHL_INVENTORY|'+JSON.stringify(value)));
  const bridge=installBhlInventory(WebSocket,{
    observeOnly:true,
    socketOpened:s=>{globalThis.BhlBossSocket?.attach(s);tracker.connect();},
    socketClosed:()=>tracker.disconnect(),
  });
  globalThis.BhlInventory=tracker;
  const timer=setInterval(()=>tracker.scan(),2500);
  addEventListener('pagehide',()=>{clearInterval(timer);tracker.disconnect();bridge.dispose();globalThis.BhlBossSocket?.dispose();},{once:true});
}
