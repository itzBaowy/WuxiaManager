import {test} from 'node:test';
import assert from 'node:assert/strict';
import {readFile} from 'node:fs/promises';
import {JSDOM} from 'jsdom';
const graphics=await readFile(new URL('../src/builds.js',import.meta.url),'utf8')+'\n'+await readFile(new URL('../src/graphics.js',import.meta.url),'utf8');
const verifiedAreaBuild='6498aff26632';
const source=await readFile(new URL('../src/area.js',import.meta.url),'utf8');
function page(url='https://bathoangluc.online/play/'){
  const dom=new JSDOM('<canvas id="unity-canvas"></canvas><script></script>',{url,runScripts:'outside-only',pretendToBeVisual:true});
  const w=dom.window;w.TextDecoder=TextDecoder;w.TextEncoder=TextEncoder;w.eval(graphics);w.eval(source);
  w.document.scripts[0].textContent=`var build = "${verifiedAreaBuild}";`;
  w.performance.getEntriesByName=name=>name==='ef:world'?[{}]:[];
  w.document.querySelector('canvas').getBoundingClientRect=()=>({left:0,top:0,width:1024,height:768});
  return w;
}
test('area readiness requires exact origin, game build and an entered character',()=>{
  const w=page();assert.equal(w.bhlAreaView(verifiedAreaBuild),'READY|1024|768');
  assert.equal(w.bhlAreaView('000000000000'),'UNVERIFIED_AREA_BUILD');
  assert.equal(w.bhlAreaView('4efa55dc6779'),'WRONG_BUILD');
  const updated=page();updated.document.scripts[0].textContent='var build="4efa55dc6779";';
  assert.equal(updated.bhlAreaView('4efa55dc6779'),'READY|1024|768');
  updated.document.scripts[0].textContent='var build="442b85214601";';
  assert.equal(updated.bhlAreaView('442b85214601'),'READY|1024|768');
  updated.document.scripts[0].textContent='var build="93e26b68c056";';
  assert.equal(updated.bhlAreaView('93e26b68c056'),'READY|1024|768');
  w.performance.getEntriesByName=()=>[];assert.equal(w.bhlAreaView(verifiedAreaBuild),'NOT_WORLD');
  const other=page('https://example.com/play/');assert.equal(other.bhlAreaView(verifiedAreaBuild),'NOT_WORLD');
});
test('area readiness rejects character-selection routes, hidden pages and shifted canvases',()=>{
  const login=page('https://bathoangluc.online/tai-khoan.html');assert.equal(login.bhlAreaView(verifiedAreaBuild),'NOT_WORLD');
  const hidden=page();Object.defineProperty(hidden.document,'hidden',{value:true});assert.equal(hidden.bhlAreaView(verifiedAreaBuild),'HIDDEN');
  const shifted=page();shifted.document.querySelector('canvas').getBoundingClientRect=()=>({left:5,top:0,width:1024,height:768});
  assert.equal(shifted.bhlAreaView(verifiedAreaBuild),'NOT_WORLD');
});
