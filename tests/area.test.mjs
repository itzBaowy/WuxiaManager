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

function pickerFixture(){
  const w=page(),slots={hud:44792,toggle:49805,current:50599,open:50604,travel:50605,
    list:50611,refresh:50613,clicked:50617};
  const offsets={session:16,ui:24,save:28,phase:8,pickerUi:8,shown:72,
    rows:52,items:8,size:12,capacity:12,data:16,shard:8};
  w.bhlAreaBinding=()=>({slots,offsets});
  const app=64,ui=128,session=256,save=384,picker=512,model=768,rows=896,items=1024;
  const heap=new Uint32Array(1024), set=(base,field,value)=>heap[(base+field)/4]=value;
  set(app,24,ui);set(app,16,session);set(session,28,save);set(save,8,2);
  set(picker,8,ui);set(model,52,rows);set(rows,8,items);set(rows,12,3);set(items,12,3);
  for(const [i,id] of [7,3,11].entries()){
    const row=1200+i*40;set(items,16+i*4,row);set(row,8,id);
  }
  const game={open:false,travel:false,loaded:true,canOpen:true,canChange:true,
    clicks:[],accepted:[],opens:0,build:'93e26b68c056'};
  w.BhlGameRuntime={build:'93e26b68c056',findApp:()=>app};
  w.BhlBuilds={documentBuild:()=>game.build};
  w.efUnity={Module:{
    HEAPU32:heap,
    dynCall_ii(slot){assert.equal(slot,slots.current);return picker;},
    dynCall_iii(slot,obj){
      if(slot===slots.hud){assert.equal(obj,ui);return 180;}
      assert.equal(obj,picker);
      if(slot===slots.open)return game.open;
      if(slot===slots.travel)return game.travel;
      assert.equal(slot,slots.list);return game.loaded?model:0;
    },
    dynCall_vii(slot,obj){
      if(slot===slots.toggle){assert.equal(obj,180);++game.opens;game.open=game.canOpen;return;}
      assert.equal(slot,slots.refresh);assert.equal(obj,picker);set(picker,72,model);
    },
    dynCall_viii(slot,obj,index,method){
      assert.equal(slot,slots.clicked);assert.equal(obj,picker);assert.equal(method,0);
      game.clicks.push(index);
      if(game.canChange){game.accepted.push(index);game.open=false;}
    }
  }};
  return {w,game,invoke:(...args)=>w.bhlSelectArea(...args)};
}
test('forwards each manual choice to the game, using the displayed shard ID and actual row order',()=>{
  const {game,invoke}=pickerFixture();
  assert.equal(invoke(4,11,true),'HANDLED');
  game.canChange=false;
  assert.equal(invoke(8,12,true),'HANDLED');
  assert.equal(invoke(4,13,true),'HANDLED');
  assert.deepEqual(game.clicks,[1,0,1]);assert.deepEqual(game.accepted,[1]);assert.equal(game.opens,2);
});
test('waits for the open picker to load without toggling it again or duplicating clicks',()=>{
  const {game,invoke}=pickerFixture();game.loaded=false;
  assert.equal(invoke(4,11,true),'LOADING');assert.equal(invoke(4,11,false),'LOADING');
  game.loaded=true;
  assert.equal(invoke(4,11,false),'HANDLED');assert.equal(invoke(4,11,false),'UNAVAILABLE');
  assert.deepEqual(game.clicks,[1]);assert.equal(game.opens,1);
});
test('honours picker refusal and excludes travel mode, closed pickers and missing rows',()=>{
  const {game,invoke}=pickerFixture();game.canOpen=false;
  assert.equal(invoke(4,11,true),'BLOCKED');game.open=true;game.travel=true;
  assert.equal(invoke(4,12,true),'BUSY');game.travel=false;
  assert.equal(invoke(5,13,true),'MISSING');game.loaded=false;
  assert.equal(invoke(4,14,true),'LOADING');game.open=false;
  assert.equal(invoke(4,14,false),'UNAVAILABLE');assert.deepEqual(game.clicks,[]);
});

test('selects an area on renamed builds and without a build parser',()=>{
  const {w,game,invoke}=pickerFixture();
  game.build='f9f41f6c515c';assert.equal(invoke(4,15,true),'HANDLED');
  delete w.BhlBuilds;assert.equal(invoke(8,16,true),'HANDLED');
  assert.deepEqual(game.clicks,[1,0]);
});
test('unrecognizable picker metadata stops before accessing the app or invoking a game method',()=>{
  const {w,game,invoke}=pickerFixture();
  w.bhlAreaBinding=()=>null;w.BhlGameRuntime.findApp=()=>assert.fail('Unexpected game call');
  assert.equal(invoke(4,15,true),'INCOMPATIBLE');
  assert.equal(game.opens,0);assert.deepEqual(game.clicks,[]);
});
