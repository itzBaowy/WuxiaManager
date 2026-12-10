// Read the synchronized main bag from the running character. All game fields and
// the catalog getter are resolved by name against the loaded module.
globalThis.createBhlBagTracker=function(publish){
  const bind=bhlCreateGameBinding([
    ['Emberfall.Boot.dll','Emberfall.Boot','EmberfallApp',{}, {session:'session'}],
    ['Emberfall.State.dll','Emberfall.State','GameSession',{}, {state:'<State>k__BackingField'}],
    ['Emberfall.State.dll','Emberfall.State','GameState',{}, {player:'Player',phase:'Phase'}],
    ['Emberfall.State.dll','Emberfall.State','PlayerState',{}, {bag:'Bag'}],
    ['Emberfall.State.dll','Emberfall.State','ItemStack',{}, {id:'Id',qty:'Count',bound:['Bound','byte']}],
    ['Emberfall.Rules.dll','Emberfall.Rules','Items',{getItem:['Get','id']},{}],
    ['Emberfall.Rules.dll','Emberfall.Rules','ItemDef',{}, {defId:'Id',name:'Name'}],
    ['mscorlib.dll','System.Collections.Generic','List`1',{}, {items:'_items',size:'_size'}],
  ]);
  let signature='',status='',items=[],updatedAt=0,revision=0,lastModule=null,connected=false;
  const maxStacks=4096;
  const names=new Map();
  function scan(force=false){
    let next='WAITING',rows=[];
    try{
      if(!connected)next='DISCONNECTED';
      else if(bhlAreaView()==='READY'){
        const m=globalThis.efUnity?.Module;
        if(m){
          if(lastModule!==m){names.clear();lastModule=m;}
          const binding=bind(m);if(!binding)throw Error('BINDING');
          const {slots:s,offsets:o}=binding;
          function read(p,offset){
            const at=p+offset;
            if(!Number.isInteger(p)||p<=0||(p&3)||!Number.isInteger(offset)||offset<0||(at&3)||at+4>m.HEAPU8.length)throw Error('ROW');
            return m.HEAPU32[at/4];
          }
          const app=BhlGameRuntime.findApp(m,s),session=app&&read(app,o.session),state=session&&read(session,o.state);
          if(state&&read(state,o.phase)===2){
            const list=read(read(state,o.player),o.bag),count=read(list,o.size),array=read(list,o.items);
            if(count>maxStacks||(count>0&&count>read(array,o.capacity)))throw Error('SIZE');
            const grouped=new Map();
            for(let i=0;i<count;i++){
              const stack=read(array,o.data+4*i),id=read(stack,o.id),qty=read(stack,o.qty);
              const bound=m.HEAPU8[stack+o.bound];
              if(!id||id>2147483647||!qty||qty>2147483647||bound>1||bound===undefined)throw Error('STACK');
              if(!grouped.has(id)){
                if(!names.has(id)){
                  // An unavailable catalog entry must not discard valid quantities.
                  try {
                    const def=m.dynCall_iii(s.getItem,id,0);
                    if(def&&read(def,o.defId)===id){
                      const str=read(def,o.name),len=str&&read(str,8);
                      if(len>0&&len<=512&&str+12+len*2<=m.HEAPU8.length){
                        const label=String.fromCharCode(...m.HEAPU16.subarray((str+12)/2,(str+12)/2+len));
                        if(label.trim()&&!/[\u0000-\u001f]/.test(label))names.set(id,label);
                      }
                    }
                  } catch { /* Retry the name on a later scan. */ }
                }
                grouped.set(id,{id,name:names.get(id)||null,count:0,bound:0,stacks:0});
              }
              const row=grouped.get(id);row.count+=qty;row.stacks++;if(bound)row.bound+=qty;
            }
            rows=[...grouped.values()].sort((a,b)=>a.id-b.id);next='READY';
          }
        }
      }
    }catch{next='INVALID_DATA';}
    const key=next==='READY'?JSON.stringify(rows):'';
    const changed=status!==next||key!==signature;
    if(next==='READY'&&changed){items=rows;updatedAt=Date.now();}
    status=next;signature=key;
    if(changed||force)publish({schema:2,source:'client-bag',status,revision:++revision,updatedAt,
      queriedAt:force?Date.now():0,namesPending:items.filter(i=>!i.name).length,items});
  }
  return {scan,connect(){connected=true;},disconnect(){connected=false;scan();},query(){scan(true);}};
};
