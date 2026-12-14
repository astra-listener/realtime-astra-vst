import assert from 'node:assert/strict'
import {spawn} from 'node:child_process'
import {createInterface} from 'node:readline'
import {join} from 'node:path'
import {chromium} from 'playwright-core'
import jsQR from 'jsqr'
import {PNG} from 'pngjs'

const fixture=spawn(process.env.OFFLINE || '../build-linux/Offline',['--companion'],{stdio:['pipe','pipe','inherit']})
const lines=createInterface({input:fixture.stdout})[Symbol.asyncIterator]()
const next=async()=> (await lines.next()).value
const send=async action=>{
  fixture.stdin.write(action+'\n')
  if (action!=='end') assert.equal(await next(),'ok')
}
let browser
try {
  const [link,qr]=(await next()).split(' ')
  const image=PNG.sync.read(Buffer.from(qr,'base64'))
  assert.equal(jsQR(new Uint8ClampedArray(image.data),image.width,image.height).data,link)
  const origin=new URL(link).origin
  assert.equal((await fetch(origin+'/events/invalid')).status,404)
  assert.equal((await fetch(origin+'/events/'+link.split('#')[1],{method:'POST'})).status,404)
  browser=await chromium.launch({executablePath:process.env.CHROMIUM})
  const errors=[]
  const screen=async(width,height)=>{
    const p=await browser.newPage({viewport:{width,height},isMobile:true,hasTouch:true})
    p.setDefaultTimeout(6000)
    p.on('pageerror',e=>errors.push(String(e)))
    p.on('request',r=>{ if(new URL(r.url()).origin!==origin) errors.push('External request') })
    await p.addInitScript(() => {
      const Source = window.EventSource
      window.EventSource = class extends Source {
        constructor(url) { super(url); window.feed = this }
      }
    })
    await p.goto(link)
    await p.getByText('Ready when you are.').waitFor()
    return p
  }
  const shot=async(p,name)=>{
    assert(await p.evaluate(()=>document.documentElement.scrollWidth<=window.innerWidth))
    if(process.env.SCREENSHOTS) await p.screenshot({path:join(process.env.SCREENSHOTS,name+'.png'),fullPage:true})
  }
  const phone=await screen(390,844)
  const tablet=await screen(1024,768)
  await send('start')
  await phone.getByText('Listening',{exact:true}).waitFor()
  await send('next')
  await phone.locator('.lead').filter({hasText:'bass holds'}).waitFor()
  // Simulate a connection failure, then advance the take during the retry.
  await phone.evaluate(()=>{ window.feed.close(); window.feed.dispatchEvent(new Event('error')) })
  await phone.getByText('Reconnecting').waitFor()
  assert(!(await phone.locator('body').innerText()).includes('bass holds'))
  await send('partial')
  await tablet.locator('.lead').filter({hasText:'rising phrase'}).waitFor()
  await send('next')
  await send('next')
  await send('next')
  for (const p of [phone,tablet]) {
    await p.locator('.lead').filter({hasText:'lonely sweetness'}).waitFor()
    assert.equal(await p.locator('article').count(),2)
    assert(!(await p.locator('body').innerText()).includes('[QUIET]'))
  }
  await shot(phone,'phone')
  await shot(tablet,'tablet')
  await phone.getByLabel('Focus mode').click()
  await phone.getByLabel('Larger text').click()
  assert.equal(await phone.locator('article').count(),0)
  await phone.setViewportSize({width:844,height:390})
  await shot(phone,'landscape')
  await tablet.getByLabel('Light theme').click()
  await shot(tablet,'light')
  await phone.reload()
  await phone.locator('.lead').filter({hasText:'lonely sweetness'}).waitFor()
  await send('stop')
  await phone.getByText('Stopped').waitFor()
  await send('clear')
  await tablet.getByText('Ready when you are.').waitFor()
  await send('end')
  await phone.getByText('Reconnecting').waitFor()
  assert.deepEqual(errors,[])
  console.log('Pairing, read-only feed, phone + tablet, streaming, quiet, display controls, reconnect, reload, stop, clear and disconnect passed')
} finally {
  fixture.stdin.end()
  fixture.kill()
  await browser?.close()
}
