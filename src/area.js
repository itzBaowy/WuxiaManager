globalThis.bhlAreaView = function bhlAreaView() {
  if (location.origin !== 'https://bathoangluc.online' || location.pathname !== '/play/') return 'NOT_WORLD';
  // Area transport depends on the active world/session, not a release hash allowlist.
  if (!performance.getEntriesByName('ef:world').length) return 'NOT_WORLD';
  return 'READY';
};

// The HUD's own picker on build 93e26b68c056. Clicked takes a row index.
globalThis.bhlSelectArea = (() => {
  const slots={hud:44792,toggle:49805,current:50599,open:50604,travel:50605,
    list:50611,refresh:50613,clicked:50617};
  const offsets={session:16,ui:24,save:28,phase:8,pickerUi:8,shown:72,
    rows:52,items:8,size:12,capacity:12,data:16,shard:8};
  let waiting=null;
  return function selectArea(area,token,first){
    if(first)waiting=null;
    if(!Number.isInteger(area)||area<1||area>50)return 'MISSING';
    if(bhlAreaView()!=='READY')return 'NOT_WORLD';
    if(globalThis.BhlBuilds?.documentBuild(document)!==BhlGameRuntime.build)return 'WRONG_BUILD';
    const m=window.efUnity?.Module;
    if(!m)return 'NOT_WORLD';
    function word(base,offset){
      const addr=base+offset;
      if(!base||base%4||addr+4>m.HEAPU32.byteLength)throw Error('Invalid picker data');
      return m.HEAPU32[addr/4];
    }
    const app=BhlGameRuntime.findApp(m);
    if(!app)return 'NOT_WORLD';
    const ui=word(app,offsets.ui),session=word(app,offsets.session);
    const save=session&&word(session,offsets.save);
    if(!ui||!save||word(save,offsets.phase)!==2)return 'NOT_WORLD';
    const current=()=>m.dynCall_ii(slots.current,0);
    const read=(slot,obj)=>m.dynCall_iii(slot,obj,0);
    let picker=current();
    if(!first&&(!waiting||waiting.token!==token||waiting.area!==area||
       waiting.picker!==picker||waiting.ui!==ui||waiting.save!==save))return 'UNAVAILABLE';
    if(picker&&word(picker,offsets.pickerUi)!==ui)return 'UNAVAILABLE';
    if(!picker||!read(slots.open,picker)){
      if(!first)return 'UNAVAILABLE';
      const hud=read(slots.hud,ui);
      if(!hud)return 'UNAVAILABLE';
      m.dynCall_vii(slots.toggle,hud,0);
      picker=current();
      if(!picker||word(picker,offsets.pickerUi)!==ui||!read(slots.open,picker))return 'BLOCKED';
    }
    if(read(slots.travel,picker))return 'BUSY';
    if(first)waiting={token,area,picker,ui,save};
    const model=read(slots.list,picker);
    if(!model)return 'LOADING';
    // Refresh populates the same displayed rows consumed by the click handler.
    if(word(picker,offsets.shown)!==model)m.dynCall_vii(slots.refresh,picker,0);
    if(word(picker,offsets.shown)!==model)return 'LOADING';
    const rows=word(model,offsets.rows);
    if(!rows)return 'LOADING';
    const count=word(rows,offsets.size);
    if(!count)return 'LOADING';
    const items=word(rows,offsets.items);
    if(!items||count>word(items,offsets.capacity))return 'UNAVAILABLE';
    let index=-1;
    for(let i=0;i<Math.min(count,50);++i){
      const row=word(items,offsets.data+i*4);
      if(!row)return 'UNAVAILABLE';
      if(word(row,offsets.shard)+1===area){
        if(index!==-1)return 'UNAVAILABLE';
        index=i;
      }
    }
    waiting=null;
    if(index<0)return 'MISSING';
    m.dynCall_viii(slots.clicked,picker,index,0);
    return 'HANDLED';
  };
})();
