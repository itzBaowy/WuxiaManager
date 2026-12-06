/* Measured: 6498aff26632 areas 16/17/50; 4efa55dc6779 area 7;
   442b85214601: UI 001 area 8 => 0E, UI 002 area 9 => 10. */
globalThis.createBhlAreaTransport = function createBhlAreaTransport(Socket, view, options={}) {
  const original = Socket.prototype.send, sockets = new Set();
  const clock=options.clock || Date.now, storage=options.storage;
  let last=0, sent=0, lastArea=0, received=0, lastMessageAt=0,lastUiPacketHex='';
  try { last=Number(storage?.getItem('bhm.area.lastRequestAt')) || 0; } catch {}
  function allowed(socket) {
    try { const u=new URL(socket.url); return u.origin==='wss://bathoangluc.online' && u.pathname==='/ws'; }
    catch { return false; }
  }
  function encode(area) {
    if(!Number.isInteger(area)||area<1||area>50)throw new Error('INVALID_AREA');
    return new Uint8Array([0x15,0xC0,0x02,0x02,0x02,2*(area-1)]);
  }
  function remember(area) {
    last=clock();lastArea=area;
    try { storage?.setItem('bhm.area.lastRequestAt',String(last)); } catch {}
  }
  Socket.prototype.send=function send(data) {
    const result=Reflect.apply(original,this,[data]);
    if(allowed(this)) {
      if(!sockets.has(this))this.addEventListener?.('message',()=>{++received;lastMessageAt=clock();});
      sockets.add(this);
      // Observe only the measured six-byte area operation, never login contents.
      let bytes;
      if(ArrayBuffer.isView(data))bytes=new Uint8Array(data.buffer,data.byteOffset,data.byteLength);
      else if(data instanceof ArrayBuffer)bytes=new Uint8Array(data);
      if(bytes?.length===6 && bytes[0]===0x15 && bytes[1]===0xC0 && bytes[2]===2 &&
         bytes[3]===2 && bytes[4]===2 && bytes[5]<=98 && bytes[5]%2===0){
        remember(bytes[5]/2+1);lastUiPacketHex=Array.from(bytes,b=>b.toString(16).padStart(2,'0')).join('').toUpperCase();
      }
    }
    return result;
  };
  function change(area,build) {
    let packet;try { packet=encode(area); }catch {return 'INVALID_AREA';}
    const state=view(build);
    if(!state.startsWith('READY|'))return state;
    const open=[...sockets].filter(s=>allowed(s)&&s.readyState===1);
    if(open.length!==1)return open.length?'AMBIGUOUS_SOCKET':'NO_SOCKET';
    if(last && clock()-last<60000)return 'COOLDOWN';
    try {
      Reflect.apply(original,open[0],[packet]);
      remember(area);++sent;
      return 'SENT';
    }catch {return 'SEND_FAILED';}
  }
  return Object.freeze({encode,change,stats:()=>({sent,lastArea,lastRequestAt:last,received,lastMessageAt,lastUiPacketHex,
    openSockets:[...sockets].filter(s=>allowed(s)&&s.readyState===1).length})});
};
if(typeof WebSocket!=='undefined' && !globalThis.BhlAreaTransport) {
  let storage;try { storage=sessionStorage; }catch {}
  globalThis.BhlAreaTransport=createBhlAreaTransport(WebSocket,
    build=>typeof globalThis.bhlAreaView==='function'?bhlAreaView(build):'NOT_WORLD',{storage});
}
