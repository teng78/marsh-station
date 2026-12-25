const {chromium}=require('playwright')
const {pathToFileURL}=require('url'),fs=require('fs'),assert=require('assert')
;(async()=>{
 const br=await chromium.launch({channel:'chrome',headless:true})
 try{
 const page=await br.newPage({viewport:{width:1250,height:970}})
 const errors=[];page.on('pageerror',e=>errors.push(e.message))
 await page.goto(pathToFileURL('outputs/回放.html').href)
 const names=await page.evaluate(()=>groups.flatMap(x=>x[1].flatMap(y=>y[1])))
 assert.equal(names.length,1574)
 assert.equal(new Set(names).size,1574)
 for(const n of names)assert(fs.existsSync('outputs/viz/'+n+'.png'),n)
 for(let i=0;i<8;i++){
  await page.locator('#nav button').nth(i).click()
  const select=page.locator('#pick')
  for(let j=0;j<await select.locator('option').count();j++){
    await select.selectOption({index:j})
    await page.evaluate(async()=>{show(frames.length-1);await $('picture').decode()})
    assert(await page.evaluate(()=>$('picture').naturalWidth===800 && $('picture').naturalHeight===600))
  }
 }
 await page.locator('#nav button').nth(2).click()
 await page.keyboard.press('ArrowRight')
 assert.equal(await page.locator('#bar').inputValue(),'1')
 await page.locator('#play').click()
 await page.waitForTimeout(450);await page.locator('#play').click()
 assert(+await page.locator('#bar').inputValue()>1)
 await page.setViewportSize({width:390,height:844})
 assert(await page.evaluate(()=>document.documentElement.scrollWidth<=390))
 assert.deepEqual(errors,[])
 console.log('PASS 8 sections, 1574 distinct frame links, endpoint decodes, step, play, 390px layout')
 }finally{await br.close()}
})().catch(e=>{console.error(e);process.exitCode=1})
