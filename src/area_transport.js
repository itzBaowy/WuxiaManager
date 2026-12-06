// Passive diagnostics for game traffic observed by the performance report.
globalThis.createBhlAreaTransport = function createBhlAreaTransport(Socket, clock=Date.now) {
  const original = Socket.prototype.send, sockets = new Set();
  let last=0, sent=0, lastArea=0, received=0, lastMessageAt=0,lastUiPacketHex='';
  function allowed(socket) {
    try { const u=new URL(socket.url); return u.origin==='wss://bathoangluc.online' && u.pathname==='/ws'; }
    catch { return false; }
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
        ++sent;last=clock();lastArea=bytes[5]/2+1;lastUiPacketHex=Array.from(bytes,b=>b.toString(16).padStart(2,'0')).join('').toUpperCase();
      }
    }
    return result;
  };
  return Object.freeze({stats:()=>({sent,lastArea,lastRequestAt:last,received,lastMessageAt,lastUiPacketHex,
    openSockets:[...sockets].filter(s=>allowed(s)&&s.readyState===1).length})});
};
if(typeof WebSocket!=='undefined' && !globalThis.BhlAreaTransport) {
  globalThis.BhlAreaTransport=createBhlAreaTransport(WebSocket);
}
