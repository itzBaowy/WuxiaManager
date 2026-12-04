// This function is serialized by chrome.scripting; keep it self-contained.
globalThis.fillRegistrationForm = function fillRegistrationForm(data) {
  const fail = (message) => ({ ok: false, message });
  if (location.origin !== 'https://bathoangluc.online' || location.pathname !== '/tai-khoan.html') {
    return fail('Hãy mở https://bathoangluc.online/tai-khoan.html#dang-ky.');
  }
  if (!data || !['account', 'email', 'password', 'password2'].every(key => typeof data[key] === 'string')) {
    return fail('Thông tin đầu vào không hợp lệ.');
  }
  if (!/^[A-Za-z0-9_]{3,20}$/.test(data.account)) {
    return fail('Tên tài khoản cần 3–20 ký tự chữ, số hoặc _.');
  }
  if (data.password.length < 8 || data.password !== data.password2) {
    return fail('Mật khẩu cần ít nhất 8 ký tự và hai lần nhập phải giống nhau.');
  }
  const forms = document.querySelectorAll('form#dang-ky');
  if (forms.length !== 1) return fail('Không tìm thấy đúng một form đăng ký. Trang có thể đã thay đổi.');
  const form = forms[0];
  if (form.closest('[hidden], [inert]') || form.getAttribute('aria-hidden') === 'true' ||
      getComputedStyle(form).display === 'none' || getComputedStyle(form).visibility === 'hidden') {
    return fail('Hãy chuyển sang mục Đăng ký trên trang trước.');
  }
  const fields = [];
  const expected = { account: 'text', email: 'email', password: 'password', password2: 'password' };
  for (const [name, type] of Object.entries(expected)) {
    const matches = form.querySelectorAll(`input[name="${name}"]`);
    if (matches.length !== 1 || matches[0].type !== type || matches[0].disabled || matches[0].readOnly) {
      return fail('Cấu trúc form đã thay đổi hoặc có trường không cho nhập. Chưa điền dữ liệu.');
    }
    const field = matches[0];
    const probe = field.cloneNode(false);
    probe.value = data[name];
    if (!probe.checkValidity() || (field.minLength >= 0 && data[name].length < field.minLength) ||
        (field.maxLength >= 0 && data[name].length > field.maxLength)) {
      return fail(`Giá trị của trường ${name} chưa đúng yêu cầu hiện tại của trang.`);
    }
    fields.push([field, data[name]]);
  }
  // Only set text fields. Do not accept terms, click controls, or submit requests.
  const setter = Object.getOwnPropertyDescriptor(HTMLInputElement.prototype, 'value').set;
  for (const [field, value] of fields) {
    setter.call(field, value);
    field.dispatchEvent(new Event('input', { bubbles: true }));
    field.dispatchEvent(new Event('change', { bubbles: true }));
  }
  if (fields.some(([field, value]) => field.value !== value)) {
    return fail('Trang đã thay đổi dữ liệu vừa điền. Hãy kiểm tra trực tiếp trên form.');
  }
  return { ok: true, message: 'Đã điền form. Chưa gửi đăng ký; trạng thái ô đồng ý được giữ nguyên. Hãy kiểm tra trên trang.' };
};
