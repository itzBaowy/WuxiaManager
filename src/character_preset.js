/* In-world settings from the normal OptionsWindow on Unity build 93e26b68c056.
   Table slots and wasm32 field offsets are specific to the framework measured for this build. */
globalThis.BhlCharacterPreset = (() => {
  const build = '93e26b68c056';
  const slots = Object.freeze({ text:90349, type:88348, find:67673, delay:33178,
    setDelay:33179, pill:33945, setPill:33946, pathOn:40150, setQuestPath:40149 });
  const layout = Object.freeze({ appSession:16, sessionClass:7178656, save:28,
    account:12, character:20, worldPhase:8, id:8, stringLength:8, stringData:12 });
  const appTypeName = 'Emberfall.Boot.EmberfallApp, Emberfall.Boot';

  // Getter, setter and UI value. These are Unity method-table slots, not file offsets.
  const globalOptions = [
    ['Đồ họa nhẹ',10182,61397,1], ['Thời tiết',64445,64446,0], ['Chớp sáng',64448,64449,0],
    ['Ngày đêm',64658,64659,0], ['Đêm sáng hơn',64660,64661,0], ['Cây, nước chuyển động',61573,61574,0],
    ['Hiện FPS',51730,51731,0], ['Chữ chạy hội thoại',60526,60527,0], ['Tên trên đầu (ẩn)',57026,57027,1],
    ['Số sát thương',57029,57030,0], ['Thu phóng',64814,64815,0], ['Rung màn hình',63352,63353,0],
    ['Camera đột phá',64803,64804,0], ['Con trỏ kiếm',64013,64014,0],
    ['Chiêu người khác (ẩn)',11087,57031,1], ['Chiêu của mình (ẩn)',57032,57033,1],
    ['Pháp bảo người khác (ẩn)',63181,63182,1], ['Pháp bảo của mình (ẩn)',63183,63184,1],
    ['Đột phá người khác',64805,64806,0],
  ];
  const sessionOptions = [
    ['Người chơi khác',37138,37139,4], ['Động phủ người khác (ẩn)',37128,37129,1],
    ['Tab Dị tượng Trúc Cơ (ẩn)',34426,34427,1], ['Tự đánh',37099,37100,0],
    ['Tự tụ lực chiêu',37111,37112,1], ['Liên tục',37101,37102,0], ['Đứng yên',37103,37104,0],
    ['Săn quái',37105,37106,0], ['Tránh boss',37107,37108,0], ['Tránh tinh anh',37109,37110,0],
    ['Hồi sinh lực',37120,37121,1], ['Ngưỡng sinh lực',37122,37123,50],
    ['Hồi linh lực',37124,37125,1], ['Ngưỡng linh lực',37126,37127,20], ['Tự hồi sinh',33180,33181,1],
    ['Tự bế quan khi thoát',33189,33190,1],
  ];
  function checkOptions(options,read,write){
    for(const [label,get,set,target] of options){
      if(read(get)===target)continue;
      write(set,target);
      if(read(get)!==target)throw Error('Game chưa xác nhận: '+label);
    }
  }

  function apply(module, account) {
    const word=(address)=>{
      const heap=module.HEAPU32;
      if(!Number.isSafeInteger(address)||address<8||(address%4)||address+4>heap.byteLength)
        throw Error('Địa chỉ cài đặt nhân vật không hợp lệ.');
      return heap[address/4];
    };
    const stack=module.asm;
    const frame=stack.stackSave();
    let app;
    try {
      const scratch=stack.stackAlloc(appTypeName.length+1);
      module.HEAPU8.set(new TextEncoder().encode(appTypeName+'\0'),scratch);
      const name=module.dynCall_iii(slots.text,scratch,0);
      const type=name && module.dynCall_iii(slots.type,name,0);
      if(!type)throw Error('Không tìm thấy kiểu EmberfallApp.');
      app=module.dynCall_iiii(slots.find,type,0,0);
    } finally { stack.stackRestore(frame); }
    if(!app)return null;
    const session=word(app+layout.appSession);
    if(!session)return null;
    if(word(session)!==word(layout.sessionClass))throw Error('Kiểu GameSession đã thay đổi.');
    const save=word(session+layout.save);
    if(!save||word(save+layout.worldPhase)!==2)return null;
    const character=word(save+layout.character), namePtr=word(save+layout.account);
    if(!character||!namePtr)return null;
    const length=word(namePtr+layout.stringLength);
    if(length!==account.length||namePtr+layout.stringData+2*length>module.HEAPU8.byteLength)return null;
    const actual=String.fromCharCode(...module.HEAPU16.subarray((namePtr+layout.stringData)/2,(namePtr+layout.stringData)/2+length));
    if(actual.toLowerCase()!==account.toLowerCase())return null;
    const id=word(character+layout.id);
    if(!id||id>0x7fffffff)return null;

    checkOptions(globalOptions, get=>module.dynCall_ii(get,0),
      (set,value)=>module.dynCall_vii(set,value,0));
    checkOptions(sessionOptions, get=>module.dynCall_iii(get,session,0),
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
    return {save,character,id,saveAddress:session+layout.save};
  }

  function install(account){
    if(location.origin!=='https://bathoangluc.online'||location.pathname!=='/play/'||!/^[a-z0-9_]{3,20}$/i.test(account))return;
    let previous=null,seenBuild=false;
    const notify=status=>window.chrome?.webview?.postMessage('BHL_PRESET|'+status);
    const timer=setInterval(()=>{
      try{
        if(!seenBuild){
          const found=BhlBuilds.documentBuild(document);
          if(!found)return;
          if(found!==build){clearInterval(timer);return;}
          seenBuild=true;
        }
        if(!performance.getEntriesByName('ef:world').length)return;
        const module=window.efUnity?.Module;
        if(!module)return;
        // The saved record can change when returning to character selection.
        if(previous && module.HEAPU32[previous.saveAddress/4]===previous.save &&
           module.HEAPU32[(previous.save+layout.worldPhase)/4]===2 &&
           module.HEAPU32[(previous.save+layout.character)/4]===previous.character &&
           module.HEAPU32[(previous.character+layout.id)/4]===previous.id)return;
        previous=apply(module,account);
        if(!previous)return;
        notify('OK');
      }catch(error){
        clearInterval(timer);notify('ERROR|'+String(error.message||error).slice(0,140));
      }
    },1800);
    window.addEventListener('pagehide',()=>clearInterval(timer),{once:true});
  }
  return Object.freeze({apply,install});
})();
