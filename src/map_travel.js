// Dispatch the client's normal world-map travel action once. The Shard field is zero-based.
globalThis.bhlMapTravel = (() => {
  const bind = bhlCreateGameBinding([
    ['Emberfall.Boot.dll','Emberfall.Boot','EmberfallApp',{}, {session:'session'}],
    ['Emberfall.State.dll','Emberfall.State','GameSession',
      {travel:['MapTravel','mapId','khu','byHand']},{save:'<State>k__BackingField'}],
    ['Emberfall.State.dll','Emberfall.State','GameState',{}, {phase:'Phase'}],
    ['Emberfall.Rules.dll','Emberfall.Rules','Maps',{name:['Name','mapId']},{}]
  ]);
  return function travel(map,name,area) {
    if (!Number.isInteger(area)||area<1||area>50) return 'MISSING';
    if (bhlAreaView()!=='READY') return 'NOT_WORLD';
    const m=window.efUnity?.Module, binding=m&&bind(m);
    if (!binding||typeof m.dynCall_iiiiii!=='function') return 'INCOMPATIBLE';
    const {slots:s,offsets:o}=binding;
    const word=(p,off)=>p && m.HEAPU32[(p+off)/4];
    const app=BhlGameRuntime.findApp(m,s);
    const session=word(app,o.session), save=word(session,o.save);
    if (!session||!save||word(save,o.phase)!==2) return 'NOT_WORLD';
    // IDs come from the game's catalog. Detect a remapped ID before requesting travel.
    const label=m.dynCall_iii(s.name,map,0);
    if (!label||word(label,8)!==name.length||
        String.fromCharCode(...m.HEAPU16.subarray((label+12)/2,(label+12)/2+name.length))!==name) return 'INCOMPATIBLE';
    return m.dynCall_iiiiii(s.travel,session,map,area-1,1,0)?'HANDLED':'BLOCKED';
  };
})();

// Enumerate the current client's world map catalog. IDs can be sparse.
globalThis.bhlResolveMapName = (() => {
  const catalogBinding=bhlCreateGameBinding([
    ['Emberfall.Rules.dll','Emberfall.Rules','Maps',{
      graph:['get_GraphMaps'], get:['Get','mapId'], label:['Name','mapId']
    },{}]
  ]);
  const cache=new WeakMap();
  const clean=s=>s.normalize('NFC').trim().replace(/\s+/gu,' ').toLowerCase();
  const fold=s=>s.normalize('NFD').replace(/\p{M}/gu,'').replace(/đ/g,'d');
  function catalog(m) {
    const binding=catalogBinding(m);
    if(!binding)throw Error('CATALOG');
    const s=binding.slots;
    const sequence=m.dynCall_ii(s.graph,0);
    if(!sequence)throw Error('CATALOG');
    const klass=m.HEAPU32[sequence/4], ptr=m.HEAPU32[(klass+8)/4];
    const end=m.HEAPU8.subarray(ptr,ptr+96).indexOf(0);
    if(!ptr||end<1)throw Error('CATALOG');
    const type=new TextDecoder().decode(m.HEAPU8.subarray(ptr,ptr+end));
    if(!/^<get_GraphMaps>d__\d+$/.test(type))throw Error('CATALOG');
    const iteratorBinding=bhlCreateGameBinding([['Emberfall.Rules.dll','',type,{
      iterator:['System.Collections.IEnumerable.GetEnumerator'],next:['MoveNext'],
      current:['System.Collections.IEnumerator.get_Current'],dispose:['System.IDisposable.Dispose']
    },{}]])(m);
    if(!iteratorBinding)throw Error('CATALOG');
    const it=iteratorBinding.slots, cursor=m.dynCall_iii(it.iterator,sequence,0);
    if(!cursor||m.HEAPU32[cursor/4]!==klass)throw Error('CATALOG');
    const rows=new Map();
    try {
      for(let n=0;m.dynCall_iii(it.next,cursor,0);n++){
        if(n>=8192)throw Error('CATALOG');
        const info=m.dynCall_iii(it.current,cursor,0);
        if(!info||info+12>m.HEAPU8.length)throw Error('CATALOG');
        // Info.Id follows the wasm32 object header. Verify its identity against Maps.Get.
        const id=m.HEAP32[(info+8)/4];
        if(id<0||m.dynCall_iii(s.get,id,0)!==info)throw Error('CATALOG');
        const label=m.dynCall_iii(s.label,id,0),length=m.HEAPU32[(label+8)/4];
        if(!label||!length||length>256||label+12+length*2>m.HEAPU8.length)throw Error('CATALOG');
        const name=String.fromCharCode(...m.HEAPU16.subarray((label+12)/2,(label+12)/2+length));
        rows.set(id,{id,name});
      }
    }finally{m.dynCall_vii(it.dispose,cursor,0);}
    if(!rows.size)throw Error('CATALOG');
    return [...rows.values()];
  }
  return function resolve(m,input){
    const key=typeof input==='string'?clean(input):'';
    if(!key)return 'MAP_UNKNOWN';
    if(!m)return 'INCOMPATIBLE';
    let rows=cache.get(m);
    if(!rows){try{rows=catalog(m);}catch{return 'INCOMPATIBLE';}cache.set(m,rows);}
    let matches=rows.filter(row=>clean(row.name)===key);
    if(!matches.length)matches=rows.filter(row=>fold(clean(row.name))===fold(key));
    if(matches.length===1)return matches[0];
    return matches.length?'MAP_AMBIGUOUS':'MAP_UNKNOWN';
  };
})();

globalThis.bhlMapTravelByName=(name,area)=>{
  if(bhlAreaView()!=='READY')return 'NOT_WORLD';
  const match=bhlResolveMapName(window.efUnity?.Module,name);
  if(typeof match==='string')return match;
  const state=bhlMapTravel(match.id,match.name,area);
  return state==='HANDLED'?'HANDLED|'+match.id:state;
};

globalThis.bhlLookupMap=name=>{
  const match=bhlResolveMapName(window.efUnity?.Module,name);
  return typeof match==='string'?match:'FOUND|'+match.id+'|'+match.name;
};
