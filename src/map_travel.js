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
