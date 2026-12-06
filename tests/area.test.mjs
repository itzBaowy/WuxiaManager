import {test} from 'node:test';
import assert from 'node:assert/strict';
import {readFile} from 'node:fs/promises';
import {JSDOM} from 'jsdom';
const source=await readFile(new URL('../src/area.js',import.meta.url),'utf8');
function page(url='https://bathoangluc.online/play/'){
  const dom=new JSDOM('<canvas id="unity-canvas"></canvas><script></script>',{url,runScripts:'outside-only',pretendToBeVisual:true});
  const w=dom.window;w.eval(source);
  w.document.scripts[0].textContent='var build = "6498aff26632";';
  w.performance.getEntriesByName=name=>name==='ef:world'?[{}]:[];
  w.document.querySelector('canvas').getBoundingClientRect=()=>({left:0,top:0,width:1024,height:768});
  return w;
}
test('area readiness allows new and absent build metadata while requiring the entered game world',()=>{
  const w=page();
  w.BhlBuilds={supports:()=>false};
  for(const metadata of ['var build="93e26b68c056";','const build="ffffffffffff";','let build="new-format";','']){
    w.document.scripts[0].textContent=metadata;
    assert.equal(w.bhlAreaView(),'READY');
  }
  w.performance.getEntriesByName=()=>[];assert.equal(w.bhlAreaView(),'NOT_WORLD');
  const other=page('https://example.com/play/');assert.equal(other.bhlAreaView(),'NOT_WORLD');
  const wrongPath=page('https://bathoangluc.online/play/other');assert.equal(wrongPath.bhlAreaView(),'NOT_WORLD');
});
test('area readiness requires the play route but works for hidden cards without a visible canvas',()=>{
  const login=page('https://bathoangluc.online/tai-khoan.html');assert.equal(login.bhlAreaView(),'NOT_WORLD');
  const hidden=page();Object.defineProperty(hidden.document,'hidden',{value:true});assert.equal(hidden.bhlAreaView(),'READY');
  const shifted=page();shifted.document.querySelector('canvas').getBoundingClientRect=()=>({left:5,top:0,width:1024,height:768});
  assert.equal(shifted.bhlAreaView(),'READY');
  const missing=page();missing.document.querySelector('canvas').remove();assert.equal(missing.bhlAreaView(),'READY');
});
