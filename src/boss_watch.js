// Read the normal shard picker model for this character's current map.
globalThis.BhlBossWatch=(()=>{
  const bind=bhlCreateGameBinding([
    ['Emberfall.State.dll','Emberfall.State','GameSession',{
      ask:['AskShards'],now:['get_ShardNow'],mine:['get_ShardMine'],
      room:['ShardRowRoom','row'],block:['ShardRowBlocker','row'],move:['MoveToShard','shard']
    },{}],
    ['Emberfall.State.dll','Emberfall.State','GameState',{}, {map:'Map',changing:['ChangingMap','byte']}],
    ['Emberfall.State.dll','Emberfall.State','MapState',{}, {mapId:'Id'}],
    ['Emberfall.State.dll','Emberfall.State','ShardView',{}, {mapView:'MapId',mineView:'Mine',on:['On','byte'],peek:['Peek','byte'],stamp:'At'}],
    ['Emberfall.State.dll','Emberfall.State','ShardRow',{}, {boss:['Boss','byte'],closed:['Closed','byte']}]
  ]);
  let cached=null,verifyAt=0,frameId=0,watchEpoch=0,wakeView=0,wakeStamp=-1;
  function stopFrames(){
    if(frameId)window.cancelAnimationFrame(frameId);
    frameId=watchEpoch=wakeView=0;wakeStamp=-1;
  }
  function publishBoard(result,map,epoch){
    if(!epoch||!result.startsWith('BOARD|')||!window.chrome?.webview)return result;
    window.chrome.webview.postMessage('BHL_BOSS_BOARD|'+epoch+'|'+map+'|'+result.slice(6));
    return '';
  }
  function startFrames(epoch){
    if(!epoch||watchEpoch===epoch||!window.requestAnimationFrame||!window.chrome?.webview)return;
    stopFrames();watchEpoch=epoch;
    function frame(){
      frameId=0;
      const c=cached;
      try{
        if(c&&last&&Date.now()<verifyAt&&window.efUnity?.Module===c.m){
          const view=c.read(c.s.now,c.session),stamp=view?c.word(view,c.o.stamp):0;
          if((view!==last.view||stamp!==last.stamp)&&(view!==wakeView||stamp!==wakeStamp)){
            wakeView=view;wakeStamp=stamp;
            publishBoard(poll(Date.now(),c.map),c.map,epoch);
          }
        }
      }finally{if(watchEpoch===epoch)frameId=window.requestAnimationFrame(frame);}
    }
    frameId=window.requestAnimationFrame(frame);
  }
  let next=0,request=null,candidate=null,attempt=null,zone=null,last=null;
  const interval=15000,timeout=8000;
  function reset(){stopFrames();cached=null;verifyAt=0;next=0;request=null;candidate=null;attempt=null;zone=null;last=null;}
  function context(){
    if(bhlAreaView()!=='READY')return null;
    const m=window.efUnity?.Module;
    if(!m)return null;
    const area=bhlAreaBinding(m),binding=bind(m);
    if(!area||!binding)throw Error('BINDING');
    const s=binding.slots,o=binding.offsets,a=area.offsets;
    function address(p,off,n){
      const k=p+off;
      if(!p||p%4||k<0||k+n>m.HEAPU8.length||(n===4&&k%4))throw Error('ROW');
      return k;
    }
    const word=(p,off)=>m.HEAPU32[address(p,off,4)/4],byte=(p,off)=>m.HEAPU8[address(p,off,1)];
    const read=(fn,obj)=>m.dynCall_iii(fn,obj,0);
    const app=BhlGameRuntime.findApp(m,area.slots);
    const session=app&&word(app,a.session),save=session&&word(session,a.save);
    if(!save||word(save,a.phase)!==2||byte(save,o.changing))return null;
    const mapObj=word(save,o.map);
    if(!mapObj)return null;
    const map=word(mapObj,o.mapId),view=read(s.now,session),mine=read(s.mine,session);
    if(map>2147483646||mine<0||mine>=50)return null;
    return {m,s,o,a,area,session,save,map,mine,view,word,byte,read};
  }
  function snapshot(c){
    const {view,word,byte,o,a}=c;
    if(!view||word(view,o.mapView)!==c.map||word(view,o.mineView)!==c.mine||byte(view,o.peek)||!byte(view,o.on))return null;
    const list=word(view,a.rows);
    if(!list)return null;
    const count=word(list,a.size),items=word(list,a.items);
    if(count<1||count>50||!items||count>word(items,a.capacity))return null;
    const rows=new Map();
    for(let i=0;i<count;i++){
      const row=word(items,a.data+i*4),id=word(row,a.shard);
      if(id>=50||rows.has(id))return null;
      rows.set(id,row);
    }
    return rows.has(c.mine)?rows:null;
  }
  function allowed(c,row){
    if(c.byte(row,c.o.closed)||!c.m.dynCall_iiii(c.s.room,c.session,row,0))return false;
    const reason=c.m.dynCall_iiii(c.s.block,c.session,row,0);
    return !reason||c.word(reason,8)===0;
  }
  function poll(time=Date.now(),mapFilter=null){
    // Most samples see the same board. Recheck the world context on a changed
    // board or at least once a second; never act using the cached context.
    if(mapFilter!==null&&cached&&time<verifyAt&&time<next&&!request&&last){
      const c=cached;
      if(window.efUnity?.Module===c.m&&c.read(c.s.now,c.session)===last.view&&
          last.view&&c.word(last.view,c.o.stamp)===last.stamp)return '';
    }
    candidate=null;
    if(!zone&&time<next)return '';
    const c=context();
    if(!c){reset();next=time+3000;return 'WORLD';}
    if(zone?.save!==c.save||zone?.map!==c.map){request=null;attempt=null;last=null;next=0;zone={save:c.save,map:c.map};}
    if(mapFilter!==null&&c.map!==mapFilter){reset();next=time+500;return 'OTHER';}
    cached=c;verifyAt=time+1000;
    const stamp=c.view?c.word(c.view,c.o.stamp):0;
    const changed=last&&(c.view!==last.view||stamp!==last.stamp);
    if(!last)last={view:c.view,stamp};
    const rows=changed?snapshot(c):null;
    if(!rows){
      if(request&&time-request.time>=timeout){request=null;return 'STALE';}
      if(!request&&time>=next){
        request={time};next=time+interval;
        c.m.dynCall_vii(c.s.ask,c.session,0);
      }
      return '';
    }
    last={view:c.view,stamp};request=null;next=time+interval;
    const marked=[...rows.keys()].filter(id=>c.byte(rows.get(id),c.o.boss)===1).sort((x,y)=>x-y);
    if(mapFilter!==null){
      let mask=0n;for(const id of marked)mask|=1n<<BigInt(id);
      return 'BOARD|'+mask.toString(16);
    }
    if(!marked.length){attempt=null;return 'CLEAR';}
    const result=(state,id)=>state+'|'+c.map+'|'+(id+1);
    if(marked.includes(c.mine)){attempt=null;return result('HERE',c.mine);}
    const id=marked.find(i=>allowed(c,rows.get(i)));
    if(id===undefined)return result('BLOCKED',marked[0]);
    if(attempt?.id===id&&time-attempt.time<30000)return result('SENT',id);
    candidate={map:c.map,save:c.save,mine:c.mine,view:c.view,stamp,id,time};
    return result('FOUND',id);
  }
  function enter(time=Date.now()){
    const target=candidate;candidate=null;
    if(!target||time-target.time>4000)return 'STALE';
    const c=context();
    if(!c||c.save!==target.save||c.map!==target.map||c.mine!==target.mine||
        c.view!==target.view||!c.view||c.word(c.view,c.o.stamp)!==target.stamp)return 'STALE';
    const row=snapshot(c)?.get(target.id);
    if(!row||c.byte(row,c.o.boss)!==1||!allowed(c,row))return 'STALE';
    const picker=c.m.dynCall_ii(c.area.slots.current,0);
    if(picker&&c.read(c.area.slots.open,picker))return 'BUSY';
    // KhuPicker.Clicked calls the same operation after checking ShardRowBlocker.
    const ok=c.m.dynCall_iiii(c.s.move,c.session,target.id,0);
    if(ok)attempt={id:target.id,time};
    return (ok?'SENT':'BLOCKED')+'|'+c.map+'|'+(target.id+1);
  }
  function follow(map,area,wave){
    if(!Number.isInteger(area)||area<1||area>50)return 'STALE';
    const c=context(),id=area-1;
    if(!c||c.map!==map)return 'OTHER';
    const result=status=>status+'|'+map+'|'+area;
    if(c.mine===id){attempt=null;return result('HERE');}
    // The first reporting card supplies the skull. Use the client's own move
    // operation immediately, even before this card has received a shard list.
    const time=Date.now();
    if(attempt?.wave===wave&&attempt?.save===c.save&&attempt.map===map&&attempt.id===id&&time-attempt.time<30000)
      return result('SENT');
    const ok=c.m.dynCall_iiii(c.s.move,c.session,id,0);
    if(ok)attempt={wave,save:c.save,map,id,time};
    return result(ok?'SENT':'BLOCKED');
  }
  function checked(fn){return (...args)=>{try{return fn(...args);}catch{reset();next=Date.now()+interval;return 'UNSUPPORTED';}};}
  return {poll:checked(poll),enter:checked(enter),board:checked((map,epoch)=>{
    const result=poll(Date.now(),map);
    if(cached?.map===map)startFrames(epoch);
    return publishBoard(result,map,epoch);
  }),follow:checked(follow),reset};
})();
