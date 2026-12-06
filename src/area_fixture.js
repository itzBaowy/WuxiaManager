// Used exclusively by --area-smoke in an isolated WebView.
window.fixtureArea=15;window.fixtureRequests=0;window.fixtureTicks=0;
setInterval(()=>++window.fixtureTicks,100);
globalThis.bhlAreaView=()=> 'READY';
globalThis.BhlBuilds={documentBuild:()=> '93e26b68c056'};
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
