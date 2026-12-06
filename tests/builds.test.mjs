import {test} from 'node:test';
import assert from 'node:assert/strict';
import {readFile} from 'node:fs/promises';
import vm from 'node:vm';
const ctx=vm.createContext({});vm.runInContext(await readFile(new URL('../src/builds.js',import.meta.url),'utf8'),ctx);
const builds=ctx.BhlBuilds;
test('parses one unambiguous release identifier without treating all features as verified',()=>{
 assert.equal(builds.read('var build = "4efa55dc6779";'),'4efa55dc6779');
 assert.equal(builds.read("const build='6498aff26632';"),'6498aff26632');
 assert.equal(builds.read('var build = "bad";'),null);
 assert.equal(builds.read('var build="6498aff26632"; let build="4efa55dc6779";'),null);
 assert.equal(builds.supports('graphics','4efa55dc6779'),true);
 assert.equal(builds.supports('eco','4efa55dc6779'),true);
 assert.equal(builds.supports('area','4efa55dc6779'),true);
 assert.equal(builds.supports('area','6498aff26632'),true);
 assert.equal(builds.supports('graphics','000000000000'),false);
});
test('442b85214601 enables measured area and frame/render capabilities independently of graphics',()=>{
 assert.equal(builds.current,'93e26b68c056');
 assert.equal(builds.supports('area','442b85214601'),true);
 assert.equal(builds.supports('graphics','442b85214601'),false);
 assert.equal(builds.supports('eco','442b85214601'),true);
 assert.equal(builds.supports('renderEco','442b85214601'),true);
 assert.equal(builds.supports('renderEco','4efa55dc6779'),false);
 assert.equal(builds.supports('area','ffffffffffff'),false);
});
test('93e26b68c056 supports area and the verified Unity loop/render hooks',()=>{
 assert.equal(builds.supports('area','93e26b68c056'),true);
 for(const feature of ['eco','renderEco'])assert.equal(builds.supports(feature,'93e26b68c056'),true);
 assert.equal(builds.supports('graphics','93e26b68c056'),false);
});
