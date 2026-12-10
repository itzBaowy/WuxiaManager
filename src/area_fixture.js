// Used exclusively by --area-smoke in an isolated WebView.
window.fixtureArea=15;window.fixtureRequests=0;window.fixtureTicks=0;
setInterval(()=>++window.fixtureTicks,100);
globalThis.bhlAreaView=()=> 'READY';
globalThis.bhlAreaBinding=()=>{
  const slots={hud:44792,toggle:49805,current:50599,open:50604,travel:50605,
    list:50611,refresh:50613,clicked:50617};
  const offsets={session:16,ui:24,save:28,phase:8,pickerUi:8,shown:72,
    rows:52,items:8,size:12,capacity:12,data:16,shard:8};
  return {slots,offsets};
};
globalThis.BhlGameRuntime={build:'93e26b68c056',findApp:()=>64};
const heap=new Uint32Array(512);
const put=(address,value)=>{heap[address/4]=value;};
put(64+24,128);put(64+16,256);put(256+28,384);put(384+8,2);put(512+8,128);
put(768+52,896);put(896+8,1024);put(896+12,2);put(1024+12,2);
put(1024+16,1200);put(1024+20,1300);put(1200+8,22);put(1300+8,21);
let opened=false;
window.efUnity={Module:{
  HEAPU32:heap,
  dynCall_ii(slot){if(slot!==50599)throw Error('Unexpected getter');return 512;},
  dynCall_iii(slot,obj){
    if(slot===44792&&obj===128)return 160;
    if(obj===512){
      if(slot===50604)return opened;
      if(slot===50605)return 0;
      if(slot===50611)return 768;
    }
    throw Error('Unexpected picker read');
  },
  dynCall_vii(slot,obj){
    if(slot===49805&&obj===160){opened=true;return;}
    if(slot===50613&&obj===512){put(512+72,768);return;}
    throw Error('Unexpected picker action');
  },
  dynCall_viii(slot,obj,index){
    if(!opened||slot!==50617||obj!==512||index!==(fixtureRequests===0?1:0))
      throw Error('Unexpected selection');
    ++fixtureRequests;
    if(fixtureRequests===1){fixtureArea=22;opened=false;}
  }
}};

// Host integration check for two consecutive map commands, including map ID zero.
globalThis.bhlLookupMap=name=>{
  if(name==='vong nguyet truc ho'||name==='Vọng Nguyệt Trúc Hồ')return 'FOUND|39|Vọng Nguyệt Trúc Hồ';
  if(name==='kinh cuc lam')return 'FOUND|1|Kinh Cức Lâm';
  return 'MAP_UNKNOWN';
};
let fixtureTravelCount=0;
globalThis.bhlMapTravelByName=(name,area)=>{
  ++fixtureTravelCount;
  const ok=fixtureTravelCount===1
    ? name==='vong nguyet truc ho' && area===2
    : fixtureTravelCount===2 && window.fixtureFirstTravel && name==='Thanh Khê Thôn' && area===1;
  if(fixtureTravelCount===1)window.fixtureFirstTravel=ok;
  return ok?'HANDLED|'+(fixtureTravelCount===1?39:0):'BLOCKED';
};

let fixtureBossMoved=false;
const fixtureSocket=new EventTarget();
const fixturePathState={map:15,khu:41,x:100,y:120,session:1,controller:2,width:100,height:100,version:0,hasPath:false};
globalThis.BhlBossPath=createBhlBossPath({
  context:()=>({...fixturePathState}),supported:()=>true,
  walk:(_c,x,y)=>{
    if(x!==936||y!==1080||fixturePathState.version!==0)throw Error('Wrong fixture boss destination');
    const version=++fixturePathState.version;
    fixturePathState.hasPath=true;
    setTimeout(()=>Object.assign(fixturePathState,{x,y,hasPath:false}),60);
    return version;
  },
  cancel:()=>{fixturePathState.hasPath=false;},
  report:(epoch,state)=>chrome.webview.postMessage('BHL_BOSS_PATH|'+epoch+'|'+state),
});
function fixtureBossPosition(){
  const uint=value=>{const bytes=[];let n=BigInt(value);do{const b=Number(n&127n);n>>=7n;bytes.push(b+(n?128:0));}while(n);return bytes;};
  const row=[964,15,58,67,1000,25,50,1].flatMap(x=>uint(x*2));
  const packet=Uint8Array.of(88,1,...row,0,...new Uint8Array(14),...uint(1n<<41n));
  fixtureSocket.dispatchEvent(new MessageEvent('message',{data:packet.buffer}));
}
const originalConfigure=BhlBossPath.configure;
BhlBossPath.configure=(map,epoch,boss,path)=>{
  originalConfigure(map,epoch,boss,path);
  if(path&&map===15&&boss===964)setTimeout(fixtureBossPosition,100);
};
BhlBossSocket=createBhlBossSocket(message=>chrome.webview.postMessage(message),map=>BhlBossWatch.requestBoard(map),BhlBossPath);
BhlBossSocket.attach(fixtureSocket);
function fixtureBoard(mark,map=2){
  // Shards 31, 40 and 41. Both VIP rows carry skulls even when 41 clears.
  const packet=Uint8Array.of(170,map*2,1,0,8,20,0,0,0,0,0,0,0,0,0,0,41,3,
    60,0,0,0,12,78,0,0,0,12,80,0,0,0,mark?12:0);
  fixtureSocket.dispatchEvent(new MessageEvent('message',{data:Uint8Array.of(222,2,82,packet.length*2,...packet).buffer}));
}
globalThis.BhlBossWatch={
  requestBoard:map=>{if(fixtureScout)fixtureBoard(true,map);},
  follow:(map,area,wave,bossType)=>{
    if(area!==41)return 'BLOCKED';
    if(bossType)return map===15&&bossType===964?'NAMED|15|41':'BLOCKED';
    if(map!==2)return 'BLOCKED';
    if(fixtureBossMoved)return 'HERE|2|41';
    fixtureBossMoved=true;setTimeout(()=>fixtureBoard(fixtureScout),30);return 'SENT|2|41';
  },
  reset:()=>{fixtureBossMoved=false;}
};
