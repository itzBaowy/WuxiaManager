import { test } from 'node:test';
import assert from 'node:assert/strict';
import { readFile } from 'node:fs/promises';
import { JSDOM } from 'jsdom';
const source = await readFile(new URL('../src/login.js', import.meta.url),'utf8');
const fixture = `<div data-user hidden><b data-name></b></div><p class="status" hidden></p><div id="khieu-nai" hidden></div>
<form id="dang-nhap"><input name="account" required minlength="3"><input name="password" type="password" required>
<input name="remember" type="checkbox" checked><button type="submit">Đăng nhập</button></form>
<form id="dang-ky"><input name="account" value="untouched"><button type="submit">Tạo tài khoản</button></form>`;
const data = {account:'formcheck_user',password:'LocalCheck_123!'};
function page(path = '/tai-khoan.html#dang-nhap') {
  const dom = new JSDOM(fixture,{url:'https://bathoangluc.online'+path,runScripts:'outside-only'});
  dom.window.eval(source); return dom;
}
test('normal login form submitted once; registration and remember unchanged',()=>{
  const dom=page(); let logins=0, registrations=0;
  const f=dom.window.document.querySelector('#dang-nhap');
  f.addEventListener('submit', e=>{e.preventDefault();logins++;});
  dom.window.document.querySelector('#dang-ky').addEventListener('submit',e=>{e.preventDefault();registrations++;});
  assert.equal(dom.window.startAccountLogin(data),'SUBMITTED');
  assert.equal(f.elements.namedItem('account').value,data.account);
  assert.equal(f.elements.namedItem('password').value,data.password);
  assert.equal(f.elements.namedItem('remember').checked,true);
  assert.match(dom.window.startAccountLogin(data),/^ERROR:/);
  assert.deepEqual([logins,registrations],[1,0]);
  assert.equal(dom.window.document.querySelector('#dang-ky input').value,'untouched');dom.window.close();
});
test('wrong page, hidden form and malformed structure do not submit',()=>{
  for(const mutate of [d=>d.reconfigure({url:'https://example.org/tai-khoan.html'}),d=>d.window.document.querySelector('#dang-nhap').hidden=true,d=>d.window.document.querySelector('#dang-nhap [name=password]').remove()]){
    const dom=page();let sent=0;dom.window.document.addEventListener('submit',e=>{e.preventDefault();sent++;});mutate(dom);
    assert.match(dom.window.startAccountLogin(data),/^ERROR:/);assert.equal(sent,0);dom.window.close();
  }
});
test('homepage authenticates only the selected visible account',()=>{
  const dom=page('/');const w=dom.window;assert.equal(w.accountLoginStatus(data.account),'WAIT');
  w.document.querySelector('[data-user]').hidden=false;w.document.querySelector('[data-name]').textContent=data.account.toUpperCase();
  assert.equal(w.accountLoginStatus(data.account),'AUTHENTICATED');
  w.document.querySelector('[data-name]').textContent='other_user';assert.match(w.accountLoginStatus(data.account),/^ERROR:/);dom.window.close();
});
test('website login errors are returned without retries',()=>{
  const dom=page();const status=dom.window.document.querySelector('.status');status.hidden=false;status.classList.add('error');status.textContent='Sai mật khẩu';
  assert.equal(dom.window.accountLoginStatus(data.account),'ERROR: Sai mật khẩu');dom.window.close();
});
test('blocked-account screen stops automation',()=>{
  const dom=page();dom.window.document.querySelector('#khieu-nai').hidden=false;
  assert.match(dom.window.accountLoginStatus(data.account),/^ERROR:/);dom.window.close();
});
test('game readiness uses observed Unity marks, not document load alone',()=>{
  const dom=page('/play/');let marks=[];dom.window.performance.getEntriesByName=name=>marks.includes(name)?[{}]:[];
  assert.equal(dom.window.gameBootStatus(),'WAIT');marks=['ef:login'];assert.match(dom.window.gameBootStatus(),/^LOGIN\|/);
  marks.push('ef:world');assert.equal(dom.window.gameBootStatus(),'WORLD');dom.window.close();
});
test('game error banner stops the flow',()=>{
  const dom=page('/play/');dom.window.performance.getEntriesByName=()=>[];
  dom.window.document.body.insertAdjacentHTML('beforeend','<div id="message"><div class="error">Failed to load game</div></div>');
  assert.equal(dom.window.gameBootStatus(),'ERROR: Failed to load game');dom.window.close();
});
test('empty required login fields do not submit',()=>{
  for(const invalid of [{...data,account:''},{...data,password:''}]){
    const dom=page();let sent=0;dom.window.document.addEventListener('submit',e=>{e.preventDefault();sent++;});
    assert.match(dom.window.startAccountLogin(invalid),/^ERROR:/);assert.equal(sent,0);dom.window.close();
  }
});
