// Normal website form submission. Credentials never enter URLs or browser storage.
globalThis.startAccountLogin = function startAccountLogin(data) {
  if (location.origin !== 'https://bathoangluc.online' || location.pathname !== '/tai-khoan.html')
    return 'ERROR: Trang đăng nhập không đúng địa chỉ.';
  if (!data || typeof data.account !== 'string' || typeof data.password !== 'string')
    return 'ERROR: Thông tin tài khoản không hợp lệ.';
  const form = document.querySelector('form#dang-nhap');
  if (!form || form.closest('[hidden], [inert]') || getComputedStyle(form).display === 'none')
    return 'ERROR: Form đăng nhập chưa hiện. Hãy kiểm tra trang.';
  const account = form.querySelector('input[name="account"]');
  const password = form.querySelector('input[name="password"]');
  const submit = form.querySelector('button[type="submit"]');
  if (!account || !password || password.type !== 'password' || !submit || submit.disabled ||
      account.disabled || password.disabled || account.readOnly || password.readOnly)
    return 'ERROR: Form đăng nhập đã thay đổi hoặc chưa sẵn sàng.';
  if (form.dataset.bhlManagerSubmitted === '1') return 'ERROR: Lượt đăng nhập này đã được gửi; không tự gửi lại.';
  const setter = Object.getOwnPropertyDescriptor(HTMLInputElement.prototype, 'value').set;
  for (const [field, value] of [[account, data.account], [password, data.password]]) {
    setter.call(field, value);
    field.dispatchEvent(new Event('input', { bubbles: true }));
    field.dispatchEvent(new Event('change', { bubbles: true }));
  }
  if (!account.checkValidity() || !password.checkValidity()) return 'ERROR: Dữ liệu không đạt yêu cầu của form đăng nhập.';
  form.dataset.bhlManagerSubmitted = '1';
  form.requestSubmit(submit);
  return 'SUBMITTED';
};

globalThis.accountLoginStatus = function accountLoginStatus(expected) {
  if (location.origin !== 'https://bathoangluc.online') return 'ERROR: Trang đã chuyển sang địa chỉ khác.';
  if (location.pathname === '/') {
    const names = Array.from(document.querySelectorAll('[data-user] [data-name]'))
      .filter(e => !e.closest('[hidden]')).map(e => e.textContent.trim()).filter(Boolean);
    if (names.some(name => name.toLowerCase() === expected.toLowerCase())) return 'AUTHENTICATED';
    if (names.length) return 'ERROR: Phiên website không thuộc tài khoản vừa chọn.';
    return 'WAIT';
  }
  if (location.pathname !== '/tai-khoan.html') return 'ERROR: Luồng đăng nhập đã chuyển sang trang khác.';
  const appeal = document.querySelector('#khieu-nai');
  if (appeal && !appeal.hidden) return 'ERROR: Website yêu cầu xử lý tài khoản bị khóa bằng thao tác thủ công.';
  const status = document.querySelector('.status');
  if (status && !status.hidden && status.classList.contains('error') && status.textContent.trim())
    return 'ERROR: ' + status.textContent.trim();
  return 'WAIT';
};

globalThis.gameBootStatus = function gameBootStatus() {
  if (location.origin !== 'https://bathoangluc.online' || location.pathname !== '/play/')
    return 'ERROR: Trang game không đúng địa chỉ.';
  if (performance.getEntriesByName('ef:world', 'mark').length) return 'WORLD';
  const error = document.querySelector('#message .error');
  if (error && error.textContent.trim()) return 'ERROR: ' + error.textContent.trim();
  if (performance.getEntriesByName('ef:login', 'mark').length)
    return 'LOGIN|' + innerWidth + '|' + innerHeight;
  return 'WAIT';
};
