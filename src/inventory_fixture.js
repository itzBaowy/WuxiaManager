// Local WebView fixture for the same bag tracker used by a running card.
(() => {
  const first=globalThis.fixtureCard==='inv_fixture_one';
  const originalCount=first?2:5;
  const heap=new Uint8Array(4096);
  const words=new Uint32Array(heap.buffer),chars=new Uint16Array(heap.buffer);
  const put=(p,offset,value)=>{words[(p+offset)/4]=value;};
  const offsets={session:8,state:8,player:20,phase:8,bag:28,id:8,qty:12,bound:24,
    defId:8,name:52,items:8,size:12,capacity:12,data:16};
  const [app,session,state,player,list,array]=[32,64,96,128,192,224];
  put(app,offsets.session,session);
  put(session,offsets.state,state);
  put(state,offsets.phase,2);
  put(state,offsets.player,player);
  put(player,offsets.bag,list);
  put(list,offsets.items,array);
  put(list,offsets.size,4);
  put(array,offsets.capacity,4);
  const catalog=new Map();
  const rows=[
    [5611,originalCount,'Mảnh Sơn Tiêu Hồn Cốt',false],
    [6910,26,'Khai Linh Thạch',false],
    [7480,1,'Mảnh Sơn Tiêu Hồn Cốt',true],
    [5613,3,'Mảnh Kim Hoàn Xà Đảm',true],
  ];
  for(const [i,[id,count,label,bound]] of rows.entries()){
    const p=320+i*32,def=512+i*64,str=800+i*256;
    put(array,offsets.data+i*4,p);
    put(p,offsets.id,id);
    put(p,offsets.qty,count);
    heap[p+offsets.bound]=Number(bound);
    put(def,offsets.defId,id);
    put(def,offsets.name,str);
    put(str,8,label.length);
    for(let j=0;j<label.length;j++)chars[(str+12)/2+j]=label.charCodeAt(j);
    catalog.set(id,def);
  }
  globalThis.bhlAreaView=()=> 'READY';
  globalThis.bhlCreateGameBinding=()=>()=>({slots:{getItem:1},offsets});
  globalThis.BhlGameRuntime={findApp:()=>app};
  globalThis.efUnity={Module:{HEAPU8:heap,HEAPU32:words,HEAPU16:chars,dynCall_iii:(_,id)=>catalog.get(id)||0}};
  const tracker=createBhlBagTracker(snapshot=>chrome.webview.postMessage('BHL_INVENTORY|'+JSON.stringify(snapshot)));
  globalThis.BhlInventory=tracker;
  tracker.connect();
  tracker.scan();
  globalThis.fixtureInventoryAction=action=>{
    if(action===0)put(320,offsets.qty,4);
    else if(action===1)tracker.disconnect();
    else if(action===2)tracker.connect();
    tracker.query();
  };
})();
