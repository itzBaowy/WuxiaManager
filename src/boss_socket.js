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
globalThis.bhlBossBoardInFrame=function(bytes,map){
  if(bytes[0]===170){
    const board=bhlDecodeBossBoard(bytes);
    return board?.map===map?board:null;
  }
  if(bytes[0]!==222||bytes.length>1048576)return null;
  let at=1,latest=null;
  while(at<bytes.length){
    let size=0,shift=0;
    for(;;){
      if(at>=bytes.length||shift>21)return null;
      const value=bytes[at++];
      size+=(value&127)*2**shift;
      if(value<128)break;
      shift+=7;
    }
    if(!size||(size&1))return null;
    const end=at+size/2;
    if(end>bytes.length)return null;
    if(bytes[at]===170){
      const board=bhlDecodeBossBoard(bytes.subarray(at,end));
      if(board?.map===map)latest=board;
    }
    at=end;
  }
  return latest;
};

globalThis.createBhlBossSocket=function(post,refresh){
  let socket=null,map=-1,epoch=0,generation=0,sequence=0,lastAccepted=0,timer=0,lastActivity=0;
  function requestIfIdle(){
    if(epoch&&socket&&Date.now()-lastActivity>=15000){
      lastActivity=Date.now();refresh(map);
    }
  }
  function configure(selected,token){
    if(selected===map&&epoch===token)return;
    ++generation;map=selected;epoch=token;lastAccepted=0;lastActivity=-Infinity;
    clearInterval(timer);timer=0;
    if(epoch){timer=setInterval(requestIfIdle,3000);requestIfIdle();}
  }
  function message(e){
    if(!epoch||e.currentTarget!==socket)return;
    const data=e.data,version=generation,id=++sequence;
    function consume(bytes){
      if(version!==generation||!epoch||id<=lastAccepted)return;
      const board=bhlBossBoardInFrame(bytes,map);
      if(!board)return;
      lastAccepted=id;lastActivity=Date.now();
      post('BHL_BOSS_BOARD|'+epoch+'|'+map+'|'+board.mask.toString(16)+'|'+board.events.toString(16));
    }
    if(data instanceof ArrayBuffer)consume(new Uint8Array(data));
    else if(ArrayBuffer.isView(data))consume(new Uint8Array(data.buffer,data.byteOffset,data.byteLength));
    else if(data instanceof Blob&&data.size>=17&&data.size<=1048576)
      data.arrayBuffer().then(buffer=>consume(new Uint8Array(buffer))).catch(()=>{});
  }
  function close(){attach(null);}
  function attach(s){
    if(s===socket)return;
    if(socket){socket.removeEventListener('message',message);socket.removeEventListener('close',close);}
    ++generation;socket=s;lastActivity=-Infinity;lastAccepted=0;
    if(socket){socket.addEventListener('message',message);socket.addEventListener('close',close);}
  }
  return {attach,configure,dispose(){configure(-1,0);attach(null);}};
};
globalThis.BhlBossSocket=createBhlBossSocket(
  message=>chrome.webview.postMessage(message),
  map=>globalThis.BhlBossWatch?.requestBoard(map)
);
