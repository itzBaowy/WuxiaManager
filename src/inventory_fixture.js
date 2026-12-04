// Local integration fixture only. Never connects to the game server.
(() => {
  const u=n=>{const b=[];do{const c=n%128;n=Math.floor(n/128);b.push(c|(n?128:0));}while(n);return b;};
  const v=n=>u(n>=0?n*2:-n*2-1),str=s=>{const b=[...new TextEncoder().encode(s)];return [...u(b.length),...b];};
  const count=globalThis.fixtureCard==='inv_fixture_one'?2:5;
  globalThis.BhlInventory=createBhlInventory({
    name:id=>id===5611?'Mảnh Sơn Tiêu Hồn Cốt':id===6910?'Khai Linh Thạch':null,
    changed:s=>chrome.webview.postMessage('BHL_INVENTORY|'+JSON.stringify(s)),
  });
  const fields=Array(76).fill('');fields[14]=`5611*${count}@0,6910*26@1`;
  BhlInventory.consume(new Uint8Array([68,...v(1),...v(0),...v(0),...v(1),...str(fields.join('|')),...v(1),...v(1)]),BhlInventoryConfig.build);
  globalThis.fixtureInventoryDelta=()=>BhlInventory.consume(new Uint8Array([94,...u(76),...u(1),...u(14),...v(0),...u(1),...u(1),...str('5611*4@0')]),BhlInventoryConfig.build);
})();
