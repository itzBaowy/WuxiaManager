// Apply settings through the options implemented by the active Unity client.
globalThis.BhlCharacterPreset = (() => {
  const globalOptions = [
    ['Đồ họa nhẹ','GraphicsQuality','Light',1],
    ['Thời tiết','WeatherPrefs','Level',0],
    ['Chớp sáng','WeatherPrefs','Flash',0],
    ['Ngày đêm','WorldLighting','Enabled',0],
    ['Đêm sáng hơn','WorldLighting','BrightNights',0],
    ['Cây, nước chuyển động','HomeSceneryFx','Motion',0],
    ['Hiện FPS','PerfOverlay','Enabled',0],
    ['Chữ chạy hội thoại','DialogueTypingPref','On',0],
    ['Tên trên đầu (ẩn)','WorldView','NamesHidden',1],
    ['Số sát thương','WorldView','DamageNumbers',0],
    ['Thu phóng','WorldZoom','Enabled',0],
    ['Rung màn hình','ScreenShake','Enabled',0],
    ['Camera đột phá','BreakthroughShow','Camera',0],
    ['Con trỏ kiếm','SwordCursor','Enabled',0],
    ['Chiêu người khác (ẩn)','WorldView','OthersFxHidden',1],
    ['Chiêu của mình (ẩn)','WorldView','OwnFxHidden',1],
    ['Pháp bảo người khác (ẩn)','PhapBaoShow','HideOthers',1],
    ['Pháp bảo của mình (ẩn)','PhapBaoShow','HideOwn',1],
    ['Đột phá người khác','BreakthroughShow','Others',0],
  ];
  const sessionOptions = [
    ['Người chơi khác','GameSession','OtherPlayersLevel',4],
    ['Động phủ người khác (ẩn)','GameSession','HideOthersHomes',1],
    ['Tab Dị tượng Trúc Cơ (ẩn)','GameSession','HideTrucCoTab',1],
    ['Tự đánh','GameSession','AutoAttack',0],
    ['Tự tụ lực chiêu','GameSession','AutoCharge',1],
    ['Liên tục','GameSession','AutoMode',0],
    ['Đứng yên','GameSession','AutoStand',0],
    ['Săn quái','GameSession','AutoHunt',0],
    ['Tránh boss','GameSession','AutoAvoidBoss',0],
    ['Tránh tinh anh','GameSession','AutoAvoidElite',0],
    ['Hồi sinh lực','GameSession','AutoHp',1],
    ['Ngưỡng sinh lực','GameSession','AutoHpBelow',50],
    ['Hồi linh lực','GameSession','AutoMp',1],
    ['Ngưỡng linh lực','GameSession','AutoMpBelow',20],
    ['Tự hồi sinh','GameSession','AutoRevive',1],
    ['Tự bế quan khi thoát','GameSession','AutoSeclusion',1],
  ];

  const sessionMethods={
    delay:['get_AutoReviveDelay'],setDelay:['set_AutoReviveDelay','value'],
    pill:['AutoPill','health'],setPill:['SetAutoPill','health','itemId'],
    pathOn:['get_AutoPathOn'],setQuestPath:['set_QuestAutoPath','value']
  };
  const optionTypes=new Map([['GameSession',sessionMethods]]);
  for(const [,type,property] of [...globalOptions,...sessionOptions]){
    if(!optionTypes.has(type))optionTypes.set(type,{});
    const methods=optionTypes.get(type),key=type+'.'+property;
    methods[key]=['get_'+property];
    methods[key+'.set']=['set_'+property,'value'];
  }
  const specs=[
    ['Emberfall.Boot.dll','Emberfall.Boot','EmberfallApp',{}, {appSession:'session'}],
    ['Emberfall.State.dll','Emberfall.State','GameState',{},
      {account:'Account',character:'Player',worldPhase:'Phase'}],
    ['Emberfall.State.dll','Emberfall.State','PlayerState',{}, {id:'Id'}]
  ];
  for(const [type,methods] of optionTypes){
    const ns=type==='GameSession'?'Emberfall.State':type==='PerfOverlay'?'Emberfall.UI':'Emberfall.World';
    specs.push([ns+'.dll',ns,type,methods,type==='GameSession'?{save:'<State>k__BackingField'}:{}]);
  }
  const bind=bhlCreateGameBinding(specs);
  function checkOptions(options,slots,read,write){
    for(const [label,type,property,target] of options){
      const key=type+'.'+property,get=slots[key],set=slots[key+'.set'];
      if(read(get)===target)continue;
      write(set,target);
      if(read(get)!==target)throw Error('Game chưa xác nhận: '+label);
    }
  }

  function apply(module, account) {
    const binding=bind(module);
    if(!binding)throw Error('Không nhận diện được các cài đặt của client đang chạy.');
    const {slots,offsets:layout}=binding;
    const word=(address)=>{
      const heap=module.HEAPU32;
      if(!Number.isSafeInteger(address)||address<8||(address%4)||address+4>heap.byteLength)
        throw Error('Địa chỉ cài đặt nhân vật không hợp lệ.');
      return heap[address/4];
    };
    const app=BhlGameRuntime.findApp(module,slots);
    const stack=module.asm;
    if(!app)return null;
    const session=word(app+layout.appSession);
    if(!session)return null;
    // wasm32 Il2CppClass stores name and namespace after image and gc_desc.
    const klass=word(session);
    const matches=(ptr,text)=>ptr>0&&ptr+text.length<module.HEAPU8.length&&
      [...text].every((c,i)=>module.HEAPU8[ptr+i]===c.charCodeAt(0))&&module.HEAPU8[ptr+text.length]===0;
    if(!klass||!matches(word(klass+8),'GameSession')||!matches(word(klass+12),'Emberfall.State'))
      throw Error('Kiểu GameSession đã thay đổi.');
    const save=word(session+layout.save);
    if(!save||word(save+layout.worldPhase)!==2)return null;
    const character=word(save+layout.character), namePtr=word(save+layout.account);
    if(!character||!namePtr)return null;
    const length=word(namePtr+8);
    if(length!==account.length||namePtr+12+2*length>module.HEAPU8.byteLength)return null;
    const actual=String.fromCharCode(...module.HEAPU16.subarray((namePtr+12)/2,(namePtr+12)/2+length));
    if(actual.toLowerCase()!==account.toLowerCase())return null;
    const id=word(character+layout.id);
    if(!id||id>0x7fffffff)return null;

    checkOptions(globalOptions,slots, get=>module.dynCall_ii(get,0),
      (set,value)=>module.dynCall_vii(set,value,0));
    checkOptions(sessionOptions,slots, get=>module.dynCall_iii(get,session,0),
      (set,value)=>module.dynCall_viii(set,session,value,0));
    if(module.dynCall_iii(slots.pathOn,session,0)){
      // QuestAutoPath takes Nullable<bool>. Its constructor stores hasValue and value as two bytes.
      const mark=stack.stackSave();
      try {
        const flag=stack.stackAlloc(2);
        module.HEAPU8.set([1,0],flag);
        module.dynCall_viii(slots.setQuestPath,session,flag,0);
      } finally { stack.stackRestore(mark); }
      if(module.dynCall_iii(slots.pathOn,session,0))throw Error('Game chưa tắt tự tìm đường.');
    }
    const delay=()=>module.dynCall_iii(slots.delay,session,0);
    const pill=health=>module.dynCall_iiii(slots.pill,session,health,0);
    if(delay()!==5)module.dynCall_viii(slots.setDelay,session,5,0);
    for(const health of [1,0]){
      if(pill(health)!==0&&!module.dynCall_iiiii(slots.setPill,session,health,0,0))
        throw Error('Game chưa nhận lựa chọn đan tự động.');
    }
    if(delay()!==5||pill(1)!==0||pill(0)!==0)throw Error('Nhân vật chưa xác nhận cài đặt hồi phục.');
    return {module,layout,save,character,id,saveAddress:session+layout.save};
  }

  function install(account){
    if(location.origin!=='https://bathoangluc.online'||location.pathname!=='/play/'||!/^[a-z0-9_]{3,20}$/i.test(account))return;
    let previous=null;
    const notify=status=>window.chrome?.webview?.postMessage('BHL_PRESET|'+status);
    const timer=setInterval(()=>{
      try{
        if(!performance.getEntriesByName('ef:world').length)return;
        const module=window.efUnity?.Module;
        if(!module)return;
        // The saved record can change when returning to character selection.
        if(previous?.module===module && module.HEAPU32[previous.saveAddress/4]===previous.save &&
           module.HEAPU32[(previous.save+previous.layout.worldPhase)/4]===2 &&
           module.HEAPU32[(previous.save+previous.layout.character)/4]===previous.character &&
           module.HEAPU32[(previous.character+previous.layout.id)/4]===previous.id)return;
        previous=apply(module,account);
        if(!previous)return;
        notify('OK');
      }catch(error){
        clearInterval(timer);notify('ERROR|'+String(error.message||error).slice(0,140));
      }
    },1800);
    window.addEventListener('pagehide',()=>clearInterval(timer),{once:true});
  }
  return Object.freeze({apply,install,bind});
})();
