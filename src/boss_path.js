(() => {
// Bosses (88) and WalkToClick were checked against this Unity WebGL build.
const BhlBossPathClient = Object.freeze({build:'483416f3863d', walkFunction:'26058', tileSize:16});

globalThis.bhlDecodeBossPositions=function(bytes){
  if(bytes?.[0]!==88||bytes.length>65536)return null;
  let cursor=1;
  function byte(){
    if(cursor>=bytes.length)throw RangeError('Bosses');
    return bytes[cursor++];
  }
  function unsigned(max){
    let value=0n;
    for(let i=0;i<max;i++){
      const b=byte();
      if(i===max-1&&b>=(max===5?16:2))throw RangeError('Bosses varint');
      value|=BigInt(b&127)<<BigInt(7*i);
      if(!(b&128))return value;
    }
    throw RangeError('Bosses varint');
  }
  function signed(){
    const value=Number(unsigned(5));
    return (value>>>1)^-(value&1);
  }
  function skip(size){
    cursor+=size;
    if(cursor>bytes.length)throw RangeError('Bosses fields');
  }
  try{
    const count=Number(unsigned(5)),rows=[];
    if(count>256)return null;
    for(let i=0;i<count;i++){
      const type=signed(),map=signed(),x=signed(),y=signed(),entity=signed();
      const hp=signed(),maxHp=signed();
      signed(); // Phase
      const flags=byte();
      if(flags&128)return null;
      skip(4);signed();unsigned(10); // Enrage timer, pillars, expiry
      if(flags&8){skip(4);signed();skip(8);} // Ultimate
      skip(8); // Daze/exposure
      if(flags&16)skip(8); // Entry animation
      if(flags&32){skip(10);signed();signed();skip(5);} // Lake mechanic
      if(flags&64){skip(1);signed();signed();signed();skip(4);} // Ken mechanic
      rows.push({type,map,x,y,entity,hp,maxHp,shards:0n});
    }
    // The optional trailer contains one unsigned 64-bit mask per row.
    if(cursor<bytes.length)for(const row of rows)row.shards=unsigned(10);
    return cursor===bytes.length?rows:null;
  }catch{return null;}
};

globalThis.createBhlBossPath=function({context,walk,cancel,report,supported,clock=Date.now}){
  const maxAge=15000;
  const tileSize=BhlBossPathClient.tileSize;
  let map=-1,epoch=0,type=0,enabled=false,lastFrame=null,job=null,status='';
  const sameWorld=(a,b)=>a&&b&&a.m===b.m&&a.session===b.session&&a.controller===b.controller&&a.map===b.map&&a.khu===b.khu;
  const inTile=(c,r)=>Math.floor(c.x/tileSize)===r.x&&Math.floor(c.y/tileSize)===r.y;
  function publish(next){
    if(status===next)return;
    status=next;
    if(epoch)report(epoch,next);
  }
  function release(c){
    if(job?.version!=null&&sameWorld(c,job.world)&&c.version===job.version&&c.hasPath)cancel(c);
    job=null;
  }
  function configure(selected,token,boss,active){
    if(map===selected&&epoch===token&&type===boss&&enabled===active)return;
    if(job){try{release(context());}catch{job=null;}}
    map=selected;epoch=token;type=boss;enabled=active;
    lastFrame=null;status='';
    if(enabled)publish(supported()?'WAIT':'BUILD');
  }
  function disconnect(){
    if(job){try{release(context());}catch{job=null;}}
    lastFrame=null;
    if(enabled)publish('WAIT');
  }
  function tick(){
    if(!enabled)return;
    try{
      if(!supported()){publish('BUILD');return;}
      if(!lastFrame&&!job){publish('WAIT');return;}
      const c=context();
      if(!c||c.map!==map||c.khu<1||c.khu>50||(c.khu>=31&&c.khu<=40)){
        release(c);publish('WAIT');return;
      }
      if(job&&!sameWorld(c,job.world))job=null;
      if(!lastFrame||!sameWorld(c,lastFrame.world)||clock()-lastFrame.at>maxAge){
        release(c);publish('WAIT');return;
      }
      const bit=1n<<BigInt(c.khu); // Bosses.Khus uses the displayed khu number.
      const candidates=lastFrame.rows.filter(r=>r.map===map&&(!type||r.type===type)&&r.type>0&&
        r.entity>0&&r.hp>0&&r.maxHp>0&&(r.shards&bit)!==0n&&r.x>=0&&r.x<c.width&&r.y>=0&&r.y<c.height);
      if(candidates.length!==1){
        release(c);publish(candidates.length?'AMBIGUOUS':'WAIT');return;
      }
      const boss=candidates[0],key=boss.type+':'+boss.entity;
      if(job?.key!==key){release(c);job={key,world:c,version:null,target:null,lastRequest:-Infinity,manual:false};}
      if(job.version!=null&&c.version!==job.version){job.version=null;job.manual=true;}
      if(job.manual){publish('MANUAL');return;}
      if(inTile(c,boss)){publish('ARRIVED');return;}
      const sameTile=job.target?.x===boss.x&&job.target?.y===boss.y;
      if(sameTile){publish(c.hasPath&&job.version!=null?'WALKING':'BLOCKED');return;}
      if(c.hasPath&&job.version==null){publish('MANUAL');return;}
      if(clock()-job.lastRequest<1200)return;
      job.target=boss;job.lastRequest=clock();
      job.version=walk(c,tileSize*boss.x+tileSize/2,tileSize*boss.y+tileSize/2);
      publish(job.version==null?'BLOCKED':'WALKING');
    }catch{job=null;publish('BUILD');}
  }
  function capture(){
    if(!enabled||!supported())return null;
    try{return context();}catch{publish('BUILD');return null;}
  }
  function observe(rows,at,world=capture()){
    if(!enabled||!rows||!world)return;
    lastFrame={rows,at,world};
    tick();
  }
  function hasLocalTarget(){
    const world=capture();
    return !!job&&!!lastFrame&&sameWorld(world,job.world)&&clock()-lastFrame.at<=maxAge;
  }
  return {configure,disconnect,tick,observe,capture,hasLocalTarget,enabled:()=>enabled&&supported()};
};

function bhlBossPathRuntime(){
  const bind=bhlCreateGameBinding([
    ['Emberfall.Boot.dll','Emberfall.Boot','EmberfallApp',{}, {session:'session',world:'world'}],
    ['Emberfall.State.dll','Emberfall.State','GameSession',{mine:['get_ShardMine']},{state:'<State>k__BackingField'}],
    ['Emberfall.State.dll','Emberfall.State','GameState',{}, {phase:'Phase',changing:['ChangingMap','byte'],map:'Map',player:'Player'}],
    ['Emberfall.State.dll','Emberfall.State','MapState',{}, {mapId:'Id'}],
    ['Emberfall.State.dll','Emberfall.State','WorldController',{}, {controller:'<Player>k__BackingField'}],
    ['Emberfall.State.dll','Emberfall.State','PlayerController',{
      walk:['WalkToClick','x','y'],clear:['ClearPath'],hasPath:['get_HasPath']
    },{owner:'session',model:'map',version:'<PathVersion>k__BackingField'}],
    ['Emberfall.State.dll','Emberfall.State','MapModel',{}, {mapData:'<Data>k__BackingField'}],
    ['Emberfall.Rules.dll','Emberfall.Rules','MapData',{}, {dataId:'<Id>k__BackingField',width:'<Width>k__BackingField',height:'<Height>k__BackingField'}],
    ['Emberfall.State.dll','Emberfall.State','PlayerState',{}, {x:'X',y:'Y'}],
  ]);
  function context(){
    if(bhlAreaView()!=='READY')return null;
    const m=globalThis.efUnity?.Module;
    if(!m)return null;
    const b=bind(m);
    if(!b)throw Error('Boss path binding');
    const {slots,offsets:o}=b;
    function i(p,k){
      const at=p+k;
      if(!p||at%4||at<0||at+4>m.HEAPU8.length)throw Error('Boss path state');
      return m.HEAP32[at/4];
    }
    const app=BhlGameRuntime.findApp(m,slots);
    const session=app&&i(app,o.session),state=session&&i(session,o.state);
    if(!state||i(state,o.phase)!==2||m.HEAPU8[state+o.changing])return null;
    const mapObject=i(state,o.map),player=i(state,o.player),world=i(app,o.world);
    const controller=world&&i(world,o.controller);
    if(!mapObject||!player||!controller||i(controller,o.owner)!==session)return null;
    const map=i(mapObject,o.mapId),khu=m.dynCall_iii(slots.mine,session,0)+1;
    const model=i(controller,o.model),data=model&&i(model,o.mapData);
    if(!data||i(data,o.dataId)!==map)return null;
    const table=m.asm.__indirect_function_table;
    const walk=table.get(slots.walk),clear=table.get(slots.clear);
    if(walk?.name!==BhlBossPathClient.walkFunction||walk.length!==4||typeof clear!=='function'||clear.length!==2)
      throw Error('Boss path method');
    return {m,session,controller,map,khu,walk,clear,width:i(data,o.width),height:i(data,o.height),
      x:i(player,o.x),y:i(player,o.y),version:i(controller,o.version),
      hasPath:!!m.dynCall_iii(slots.hasPath,controller,0),readVersion:()=>i(controller,o.version)};
  }
  let assetVerified=false;
  function supported(){
    if(!assetVerified){
      const path='/play/Build/'+BhlBossPathClient.build+'/Web.wasm';
      assetVerified=performance.getEntriesByType('resource').some(entry=>{
        const url=new URL(entry.name,location.href);
        return url.protocol==='https:'&&(url.hostname==='cdn.bathoangluc.online'||url.hostname==='bathoangluc.online')&&url.pathname===path;
      });
    }
    return assetVerified;
  }
  return createBhlBossPath({context,supported,
    walk:(c,x,y)=>c.walk(c.controller,x,y,0)===1?c.readVersion():null,
    cancel:c=>c.clear(c.controller,0),
    report:(epoch,state)=>chrome.webview.postMessage('BHL_BOSS_PATH|'+epoch+'|'+state),
  });
}
if(typeof window!=='undefined'&&typeof bhlCreateGameBinding==='function'){
  globalThis.BhlBossPath=bhlBossPathRuntime();
}
})();
