/* Feature compatibility measured separately; hashes are release IDs, not offsets. */
globalThis.BhlBuilds = (() => {
  const current='93e26b68c056';
  const verified=Object.freeze({
    graphics:Object.freeze(['6498aff26632','4efa55dc6779','93e26b68c056']),
    accountPreset:Object.freeze(['93e26b68c056']),
    eco:Object.freeze(['6498aff26632','4efa55dc6779','442b85214601','93e26b68c056']),
    renderEco:Object.freeze(['442b85214601','93e26b68c056']),
    area:Object.freeze(['6498aff26632','4efa55dc6779','442b85214601','93e26b68c056']),
  });
  function read(html) {
    const ids=[...new Set([...String(html).matchAll(/\b(?:var|let|const)\s+build\s*=\s*['"]([0-9a-f]{12})['"]/g)].map(m=>m[1]))];
    return ids.length===1?ids[0]:null;
  }
  function documentBuild(doc) {return read([...doc.scripts].map(s=>s.textContent).join('\n'));}
  function supports(feature,build) {return !!verified[feature]?.includes(build);}
  return Object.freeze({current,verified,read,documentBuild,supports});
})();
