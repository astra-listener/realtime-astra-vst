import React, {useEffect, useState} from 'react'
import {createRoot} from 'react-dom/client'

const token = location.hash.slice(1)
const paired = /^[a-f0-9]{32}$/.test(token)

function useListener() {
  const [take, setTake] = useState(null)
  const [status, setStatus] = useState(paired ? 'Connecting' : 'Unpaired')
  useEffect(() => {
    if (!paired) return
    let source, timer, watchdog
    function close() {
      source?.close()
      clearTimeout(timer)
      clearTimeout(watchdog)
    }
    function retry() {
      close()
      setStatus('Reconnecting')
      setTake(null)
      timer = setTimeout(connect, 2000)
    }
    function check() {
      clearTimeout(watchdog)
      watchdog = setTimeout(retry, 8000)
    }
    function connect() {
      close()
      source = new EventSource('/events/'+token)
      source.onerror = retry
      source.onmessage = event => {
        check()
        setTake(JSON.parse(event.data))
        setStatus('Connected')
      }
      source.addEventListener('pulse',check)
      check()
    }
    function resume() {
      if (!document.hidden) connect()
    }
    connect()
    document.addEventListener('visibilitychange',resume)
    window.addEventListener('pageshow',resume)
    window.addEventListener('pagehide',close)
    return () => {
      close()
      document.removeEventListener('visibilitychange',resume)
      window.removeEventListener('pageshow',resume)
      window.removeEventListener('pagehide',close)
    }
  },[])
  return [take,status]
}

function Mark() {
  return <svg viewBox="0 0 32 32" width="32" height="32" aria-hidden="true">
    {[10,21,30,16,24,12].map((h,i)=>
      <rect key={i} x={2+5*i} y={(32-h)/2} width="2.7" height={h} rx="1.4"/>)}
  </svg>
}

function Button({name, action, pressed, children, disabled}) {
  return <button title={name} aria-label={name} onClick={action}
    disabled={disabled} aria-pressed={pressed}>{children}</button>
}

function App() {
  const [take, connection] = useListener()
  const [focus,setFocus] = useState(false)
  const [light,setLight] = useState(false)
  const [size,setSize] = useState(1)
  const [latest,...earlier] = take?.comments || []
  const waiting = !take ? (paired ? 'Waiting for Astra…' : 'Pair this screen')
    : take.active ? 'Listening…' : 'Ready when you are.'
  const help = !take ? 'Check your Wi-Fi and scan the QR code in the Companion tab of Astra Listener.'
    : take.active ? 'Your next observation will appear here.' : 'Press Start in Astra Listener to begin a take.'
  return <div className={'page'+(light?' light':'')+(focus?' focus':'')+' size'+size}>
    <header>
      <div className="brand"><Mark/>Astra Listener</div>
      <nav aria-label="Reading controls">
        <Button name="Smaller text" disabled={size===0} action={()=>setSize(size-1)}>A−</Button>
        <Button name="Larger text" disabled={size===3} action={()=>setSize(size+1)}>A+</Button>
        <Button name="Light theme" pressed={light} action={()=>setLight(!light)}>
          <svg viewBox="0 0 24 24"><circle cx="12" cy="12" r="4"/><path d="M12 2v2m0 16v2M2 12h2m16 0h2M5 5l1.5 1.5m11 11L19 19M5 19l1.5-1.5m11-11L19 5"/></svg>
        </Button>
        <Button name="Focus mode" pressed={focus} action={()=>setFocus(!focus)}>
          <svg viewBox="0 0 24 24"><path d={focus?'M8 3v5H3m18 0h-5V3M3 16h5v5m8 0v-5h5':'M3 8V3h5m8 0h5v5M3 16v5h5m8 0h5v-5'}/></svg>
        </Button>
      </nav>
    </header>
    <main>
      <section className="current">
        <div className="meta">
          <div role="status" className={take?'online':'offline'}><i/>{take?.state || connection}</div>
          {take && <span>{take.mode}{take.mode==='Mock'?' · simulated':''}</span>}
          {latest && <time>{latest.range}</time>}
        </div>
        <div aria-live="polite" aria-busy={Boolean(latest?.streaming)}>
          <p className="lead" key={latest?.id || waiting}>{latest?.text || waiting}
            {latest?.streaming && <b className="cursor"/>}</p>
        </div>
        {!latest && <p className="help">{help}</p>}
      </section>
      {!focus && earlier.length>0 && <section className="earlier">
        <h2>Earlier in this take</h2>
        {earlier.map(note=><article key={note.id}><time>{note.range}</time><p>{note.text}</p></article>)}
      </section>}
    </main>
    <footer><a href="https://github.com/astra-listener/realtime-astra-vst/releases/tag/v0.7.0"
      target="_blank" rel="noreferrer">Source code · AGPLv3</a></footer>
  </div>
}

createRoot(document.getElementById('root')).render(<App/>)
