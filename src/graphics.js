/* Verified feature builds are centralized in builds.js. */
globalThis.BhlGraphics = (() => {
  'use strict';
  const config = Object.freeze({
    build: BhlBuilds.current, database: '/idbfs', version: 21, store: 'FILE_DATA',
    directory: '/idbfs/74900e0b235c5da843a6f734e92b44e4',
    values: Object.freeze({ 'ef.gfx.light': 1, 'ef.gfx.weather': 0, 'ef.gfx.weather_flash': 0 }),
  });
  const header = Uint8Array.from([85,110,105,116,121,80,114,102,0,0,1,0,0,0,16,0]);
  const utf8 = new TextDecoder('utf-8', { fatal: true });
  const encoder = new TextEncoder();
  const path = config.directory + '/PlayerPrefs';
  const backupPath = path + '.bhm-before-graphics';

  function decode(input) {
    const bytes = new Uint8Array(input);
    if (bytes.length < 16 || bytes.length > 2 * 1024 * 1024 || header.some((v,i) => bytes[i] !== v))
      throw new Error('Định dạng PlayerPrefs không được hỗ trợ; giữ nguyên tệp.');
    let pos = 16;
    function read(length) {
      if (length === undefined) {
        if (pos >= bytes.length) throw new Error('PlayerPrefs bị cắt ngắn.');
        length = bytes[pos++];
      }
      // Only short-string encoding has been measured in this build.
      if (length >= 128 || pos + length > bytes.length)
        throw new Error('PlayerPrefs chứa độ dài chuỗi chưa được xác minh; giữ nguyên tệp.');
      const value = bytes.slice(pos, pos + length); pos += length; return value;
    }
    const records = [];
    const seen = new Set();
    while (pos < bytes.length) {
      const key = read(), name = utf8.decode(key);
      if (pos >= bytes.length) throw new Error('PlayerPrefs thiếu giá trị.');
      const type = bytes[pos++];
      const value = read(type === 254 ? 4 : type);
      if (seen.has(name)) throw new Error('PlayerPrefs có khóa trùng.');
      seen.add(name); records.push({ name, key, value, type });
    }
    if (pos !== bytes.length) throw new Error('PlayerPrefs có dữ liệu thừa; giữ nguyên tệp.');
    return records;
  }
  function encode(records) {
    if (records.length > 32767) throw new Error('PlayerPrefs quá nhiều khóa.');
    const out = [...header];
    for (const {key,value,type} of records) {
      if (key.length >= 128 || value.length >= 128) throw new Error('Chuỗi PlayerPrefs chưa được hỗ trợ.');
      if (type !== 254 && type !== value.length || type === 254 && value.length !== 4)
        throw new Error('Kiểu PlayerPrefs không khớp dữ liệu.');
      out.push(key.length,...key,type,...value);
    }
    return Uint8Array.from(out);
  }
  function patch(input, values = config.values) {
    const records = input ? decode(input) : [];
    for (const name of Object.keys(config.values)) {
      if (![0,1,2].includes(values[name])) throw new Error('Preset đồ họa chưa được xác minh.');
      const value = new Uint8Array(4); new DataView(value.buffer).setInt32(0,values[name],true);
      const old = records.find(r => r.name === name);
      if (old) { old.value = value; old.type = 254; }
      else records.push({ name, key: encoder.encode(name), value, type:254 });
    }
    return encode(records);
  }
  const displayAndGraphics = Object.freeze({
    ...config.values, 'ef.light.on':0, 'ef.light.bright':0, 'ef.home.scenery_motion':0,
    'ef.perf':0, ef_dialogue_typing:0, 'opt.namesHidden':1, 'opt.damageNumbers':0,
    'opt.zoom':0, 'opt.screenShake':0, 'opt.breakthroughCamera':0, 'opt.swordCursor':0,
    'opt.othersFxHidden':1, 'opt.ownFxHidden':1, 'opt.phapBaoHideOthers':1,
    'opt.breakthroughOthers':0, 'opt.phapBaoHideOwn':1, 'opt.autopath':'0',
  });
  const accountOptions = Object.freeze({
    showplayers:'0', hidehomes:'1', hidetrucco:'1', autoattack:'0', autocharge:'1',
    autoone:'0', autostand:'0', autohunt:'0', autoavoidboss:'0', autoavoidelite:'0',
    autohp:'1', autohpat:'50', automp:'1', autompat:'20', autorevive:'1', autobequan:'1',
  });

  function settingsFor(account, records) {
    if (!/^[A-Za-z0-9_]{3,20}$/.test(account)) throw new Error('Tên tài khoản không hợp lệ.');
    const names=new Set(records.map(r=>r.name));
    const accountKeys=[...new Set([account,account.toLowerCase()])];
    const settings={...displayAndGraphics};
    for(const key of accountKeys){
      const prefix='acc.'+key+'.opt.';
      const ids=new Set();
      const selected=records.find(r=>r.name==='ui.chon_nv.last.'+key);
      if(selected && selected.type!==254){
        const id=utf8.decode(selected.value);if(/^[1-9]\d{0,9}$/.test(id))ids.add(id);
      }
      for(const name of names){
        if(!name.startsWith(prefix))continue;
        const match=/^(?:autorevivesec\.|ntseen\.|pillq|pille)([1-9]\d{0,9})$/.exec(name.slice(prefix.length));
        if(match)ids.add(match[1]);
      }
      for(const [option,value] of Object.entries(accountOptions))settings[prefix+option]=value;
      for(const id of ids){
        settings[prefix+'autorevivesec.'+id]='5';
      }
    }
    return settings;
  }

  function applyValues(records,settings){
    const byName=new Map(records.map(r=>[r.name,r]));
    for(const [name,desired] of Object.entries(settings)){
      const isInt=typeof desired==='number';
      const value=isInt?new Uint8Array(4):encoder.encode(desired);
      if(isInt)new DataView(value.buffer).setInt32(0,desired,true);
      const record={name,key:encoder.encode(name),type:isInt?254:value.length,value};
      byName.set(name,record);
    }
    return encode([...byName.values()]);
  }
  function request(req) {
    return new Promise((ok,no) => { req.onsuccess=()=>ok(req.result); req.onerror=()=>no(req.error); });
  }
  async function open() {
    const req = indexedDB.open(config.database,config.version);
    req.onupgradeneeded = event => {
      if (event.oldVersion !== 0) { req.transaction.abort(); return; }
      const store = req.result.createObjectStore(config.store);
      store.createIndex('timestamp','timestamp',{unique:false});
    };
    const db = await request(req);
    if (!db.objectStoreNames.contains(config.store)) { db.close(); throw new Error('IndexedDB thiếu FILE_DATA.'); }
    return db;
  }
  async function apply(account) {
    if (location.origin !== 'https://bathoangluc.online' || !['/','/tai-khoan.html'].includes(location.pathname))
      throw new Error('Chỉ chuẩn bị setting trước khi tải game trên đúng website.');
    const response = await fetch('/play/',{credentials:'same-origin',cache:'no-store'});
    if (!response.ok) throw new Error('Không kiểm tra được build game.');
    const html = await response.text();
    const build=BhlBuilds.read(html);
    if(!build)throw new Error('Không đọc được mã build game duy nhất.');
    if(!BhlBuilds.supports('graphics',build))return {applied:false,build,reason:'UNVERIFIED_BUILD'};
    const db = await open();
    let settings;
    try {
      await new Promise((ok,no) => {
        const tx=db.transaction(config.store,'readwrite'), store=tx.objectStore(config.store);
        tx.oncomplete=()=>ok(); tx.onabort=()=>no(tx.error || new Error('Không lưu được setting.'));
        const req=store.get(path);
        req.onsuccess=()=>{
          try {
            const original=req.result;
            const rows=original?decode(original.contents):[];
            settings=BhlBuilds.supports('accountPreset',build)?settingsFor(account,rows):config.values;
            const contents=applyValues(rows,settings);
            if (original && contents.length === original.contents.length && contents.every((v,i)=>v===original.contents[i])) return;
            // Keep the last original in the same atomic transaction as the change.
            if (original) store.put(original,backupPath);
            if (!original) store.put({timestamp:new Date(),mode:16895},config.directory);
            store.put({...original,timestamp:new Date(),mode:original?.mode ?? 33206,contents},path);
          } catch (error) { tx.abort(); no(error); }
        };
      });
      const saved=await request(db.transaction(config.store).objectStore(config.store).get(path));
      const entries=decode(saved.contents);
      if (Object.entries(settings).some(([name,value])=>{
        const entry=entries.find(r=>r.name===name);
        if(!entry)return true;
        if(typeof value==='string')return entry.type===254||utf8.decode(entry.value)!==value;
        return entry.type!==254||new DataView(entry.value.buffer,entry.value.byteOffset,4).getInt32(0,true)!==value;
      }))
        throw new Error('Giá trị đồ họa đọc lại không khớp.');
      return {applied:true,build,count:Object.keys(settings).length};
    } finally { db.close(); }
  }
  return Object.freeze({config,decode,encode,patch,apply,settingsFor,applyValues});
})();
