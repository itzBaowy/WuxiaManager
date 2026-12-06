globalThis.bhlAreaView = function bhlAreaView() {
  if (location.origin !== 'https://bathoangluc.online' || location.pathname !== '/play/') return 'NOT_WORLD';
  // Area transport depends on the active world/session, not a release hash allowlist.
  if (!performance.getEntriesByName('ef:world').length) return 'NOT_WORLD';
  const canvas = document.querySelector('#unity-canvas'), r = canvas?.getBoundingClientRect();
  if (!r || r.width < 1 || r.height < 1 || r.left !== 0 || r.top !== 0) return 'NOT_WORLD';
  if (document.hidden) return 'HIDDEN';
  return `READY|${innerWidth}|${innerHeight}`;
};
