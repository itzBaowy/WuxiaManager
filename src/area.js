globalThis.bhlAreaView = function bhlAreaView() {
  if (location.origin !== 'https://bathoangluc.online' || location.pathname !== '/play/') return 'NOT_WORLD';
  // Area transport depends on the active world/session, not a release hash allowlist.
  if (!performance.getEntriesByName('ef:world').length) return 'NOT_WORLD';
  return 'READY';
};
