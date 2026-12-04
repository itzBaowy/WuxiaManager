globalThis.bhlAreaView = function bhlAreaView(expectedBuild) {
  if (location.origin !== 'https://bathoangluc.online' || location.pathname !== '/play/') return 'NOT_WORLD';
  if(globalThis.BhlBuilds && !BhlBuilds.supports('area',expectedBuild))return 'UNVERIFIED_AREA_BUILD';
  const builds = [...document.scripts].flatMap(s => [...s.textContent.matchAll(/var build\s*=\s*"([0-9a-f]{12})"/g)].map(m => m[1]));
  if (!builds.includes(expectedBuild)) return 'WRONG_BUILD';
  if (!performance.getEntriesByName('ef:world').length) return 'NOT_WORLD';
  const canvas = document.querySelector('#unity-canvas'), r = canvas?.getBoundingClientRect();
  if (!r || r.width < 1 || r.height < 1 || r.left !== 0 || r.top !== 0) return 'NOT_WORLD';
  if (document.hidden) return 'HIDDEN';
  return `READY|${innerWidth}|${innerHeight}`;
};
