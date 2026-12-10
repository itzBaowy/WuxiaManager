// Incoming current-map ShardView. Build 483416f3863d uses message 170,
// a sparse row list, and distinct Boss (bit 2) and Event (bit 3) flags.
globalThis.bhlDecodeBossBoard=function(bytes){
  if(!bytes||bytes[0]!==170||bytes.length<17||bytes.length>2048)return null;
  let at=1;
  function byte(){if(at>=bytes.length)throw RangeError();return bytes[at++];}
  function uint(){
    let value=0;
    for(let shift=0;shift<=28;shift+=7){
      const b=byte();if(shift===28&&b>15)throw RangeError();
      value+=(b&127)*2**shift;
      if(b<128)return value;
    }
    throw RangeError();
  }
  const sint=()=>{const n=uint();return (n>>>1)^-(n&1);};
  try{
    const map=sint(),flags=byte(),mine=sint();
    if(map<0||mine<0||mine>=50||(flags&1)===0||(flags&16)!==0||(flags&~63)!==0)return null;
    sint();sint(); // soft and hard caps
    at+=8;byte();sint(); // two float32 timers, placement and suggested shard
    const ready=uint(),count=uint();
    if(ready>64||count>64)return null;
    let mask=0n,events=0n,previous=-1,mineListed=mine<ready;
    for(let i=0;i<count;i++){
      const shard=sint();sint();byte();sint();const rowFlags=byte();
      if(shard<=previous||shard>=64||(rowFlags&~15)!==0)return null;
      previous=shard;
      if(shard===mine)mineListed=true;
      if(shard<50){
        const bit=1n<<BigInt(shard);
        if(rowFlags&4)mask|=bit;
        if(rowFlags&8)events|=bit;
      }
    }
    return at===bytes.length&&mineListed?{map,mine,mask,events}:null;
  }catch{return null;}
};

// A batch (222) prefixes each complete message with its zigzag byte length.
// Walk boundaries only. Other messages can contain arbitrary bytes, including 170.
function bossMessages(bytes){
  if(bytes.length>1048576)return [];
  if(bytes[0]!==222)return [bytes];
  let at=1;
  const messages=[];
  while(at<bytes.length){
    let size=0,shift=0;
    for(;;){
      if(at>=bytes.length||shift>21)return [];
      const value=bytes[at++];
      size+=(value&127)*2**shift;
      if(value<128)break;
      shift+=7;
    }
    if(!size||(size&1))return [];
    const end=at+size/2;
    if(end>bytes.length)return [];
    if(bytes[at]===170||bytes[at]===88)messages.push(bytes.subarray(at,end));
    at=end;
  }
  return messages;
}
globalThis.bhlBossBoardInFrame=function(bytes,map){
  let latest=null;
  for(const message of bossMessages(bytes)){
    const board=bhlDecodeBossBoard(message);
    if(board?.map===map)latest=board;
  }
  return latest;
};

globalThis.createBhlBossSocket=function(post,refresh,route=globalThis.BhlBossPath){
  let socket=null,map=-1,epoch=0,generation=0,sequence=0,lastBoard=0,lastBoss=0,timer=0,lastActivity=0;
  let bossType=0,pathEnabled=false,pathTimer=0;
  function requestIfIdle(){
    if(epoch&&socket&&Date.now()-lastActivity>=15000){
      lastActivity=Date.now();refresh(map);
    }
  }
  function configure(selected,token,type=0,walk=false){
    const active=!!(token&&walk);
    if(selected===map&&epoch===token&&bossType===type&&pathEnabled===active)return;
    const boardChanged=selected!==map||epoch!==token;
    ++generation;map=selected;epoch=token;bossType=type;pathEnabled=active;lastBoss=0;
    route?.configure(map,epoch,type,active);
    clearInterval(pathTimer);pathTimer=active&&route?setInterval(()=>route.tick(),500):0;
    if(boardChanged){
      lastBoard=0;lastActivity=-Infinity;
      clearInterval(timer);timer=0;
      if(epoch){timer=setInterval(requestIfIdle,3000);requestIfIdle();}
    }
  }
  function message(e){
    if(!epoch||e.currentTarget!==socket)return;
    const data=e.data,version=generation,id=++sequence,receivedAt=Date.now();
    const pendingWorld=data instanceof Blob&&route?.enabled()?route.capture():undefined;
    function consume(bytes){
      if(version!==generation||!epoch)return;
      let board=null,rows=null,hasBoss=false;
      for(const message of bossMessages(bytes)){
        if(message[0]===170&&id>lastBoard){
          const candidate=bhlDecodeBossBoard(message);
          if(candidate?.map===map)board=candidate;
        }
        if(message[0]===88&&id>lastBoss&&route?.enabled()){
          hasBoss=true;
          rows=bhlDecodeBossPositions(message);
        }
      }
      if(board){
        lastBoard=id;lastActivity=receivedAt;
        post('BHL_BOSS_BOARD|'+epoch+'|'+map+'|'+board.mask.toString(16)+'|'+board.events.toString(16));
      }
      if(hasBoss)lastBoss=id;
      if(rows)route.observe(rows,receivedAt,pendingWorld);
    }
    if(data instanceof ArrayBuffer)consume(new Uint8Array(data));
    else if(ArrayBuffer.isView(data))consume(new Uint8Array(data.buffer,data.byteOffset,data.byteLength));
    else if(data instanceof Blob&&data.size>=2&&data.size<=1048576)
      data.arrayBuffer().then(buffer=>consume(new Uint8Array(buffer))).catch(()=>{});
  }
  function close(){attach(null);}
  function attach(s){
    if(s===socket)return;
    if(socket){socket.removeEventListener('message',message);socket.removeEventListener('close',close);}
    ++generation;socket=s;lastActivity=-Infinity;lastBoard=lastBoss=0;
    route?.disconnect();
    if(socket){socket.addEventListener('message',message);socket.addEventListener('close',close);}
  }
  return {attach,configure,dispose(){configure(-1,0);attach(null);}};
};
globalThis.BhlBossSocket=createBhlBossSocket(
  message=>chrome.webview.postMessage(message),
  map=>globalThis.BhlBossWatch?.requestBoard(map)
);
