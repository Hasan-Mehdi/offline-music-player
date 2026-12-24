// Headless-Edge harness for the "Coda. One weekend." film.
// Reuses viz/film's puppeteer-core (no new node_modules).
//
//   node viz/coda/capture.js preview [t1 t2 ...]   -> preview/*.png at key times
//   node viz/coda/capture.js render  [fps] [n]     -> frames/%05d.png + audio_cues.json, by n browsers (4)
//   node viz/coda/capture.js smoke                 -> load + controls + font check
const http = require('http');
const fs = require('fs');
const path = require('path');
const puppeteer = require(path.join(__dirname, '..', 'film', 'node_modules', 'puppeteer-core'));

const DIR = __dirname;
const EDGE = 'C:\\Program Files (x86)\\Microsoft\\Edge\\Application\\msedge.exe';
const MIME = {'.html':'text/html','.json':'application/json','.js':'text/javascript',
  '.woff2':'font/woff2','.m4a':'audio/mp4','.png':'image/png','.jpg':'image/jpeg'};

function serve(){
  return new Promise(res=>{
    const s=http.createServer((req,rq)=>{
      let p=decodeURIComponent(req.url.split('?')[0]); if(p==='/')p='/coda.html';
      const f=path.join(DIR,p);
      if(!f.startsWith(DIR)||!fs.existsSync(f)){rq.writeHead(404);return rq.end();}
      rq.writeHead(200,{'Content-Type':MIME[path.extname(f)]||'application/octet-stream'});
      fs.createReadStream(f).pipe(rq);
    });
    s.listen(0,'127.0.0.1',()=>res(s));
  });
}

// node viz/coda/capture.js web  -> assets/web.png, the web player's Home (server.py must be up)
async function shootWeb(){
  const browser=await puppeteer.launch({executablePath:EDGE,headless:'new',
    args:['--no-sandbox','--force-color-profile=srgb','--hide-scrollbars']});
  const page=await browser.newPage();
  await page.setViewport({width:1440,height:900,deviceScaleFactor:1});
  await page.goto('http://127.0.0.1:5000/',{waitUntil:'networkidle0',timeout:120000});
  await new Promise(r=>setTimeout(r,2500));
  await page.screenshot({path:path.join(DIR,'assets','web.png')});
  await browser.close();
  console.log('wrote assets/web.png');
}

(async()=>{
  const mode=process.argv[2]||'preview';
  if(mode==='web'){ await shootWeb(); return; }
  const page_file=process.env.CODA_PAGE||'coda.html';
  const srv=await serve();
  const port=srv.address().port;
  const errs=[], q = mode==='smoke' ? '' : '?capture=1';
  const open=async()=>{
    const browser=await puppeteer.launch({executablePath:EDGE,headless:'new',
      args:['--no-sandbox','--force-color-profile=srgb','--hide-scrollbars',
            '--autoplay-policy=no-user-gesture-required']});
    const page=await browser.newPage();
    await page.setViewport({width:1920,height:1080,deviceScaleFactor:1});
    page.on('pageerror',e=>{errs.push('PAGEERR: '+e.message);console.log('PAGEERR:',e.message);});
    page.on('console',m=>{if(m.type()==='error'){errs.push('CONSOLE: '+m.text());console.log('CONSOLE:',m.text());}});
    await page.goto(`http://127.0.0.1:${port}/${page_file}${q}`,{waitUntil:'load'});
    await page.waitForFunction('window.__ready===true',{timeout:60000});
    await new Promise(r=>setTimeout(r,400));
    return {browser,page};
  };
  const {browser,page}=await open();

  if(mode==='smoke'){
    const info=await page.evaluate(async()=>({
      fonts:['120px "Archivo Black"','400 30px Archivo','600 30px Archivo','500 30px Inconsolata'].map(f=>document.fonts.check(f)),
      dur:window.__filmDuration, cues:window.AUDIO_CUES.length, sfx:window.SFX_CUES.length,
      standalone:!!window.__CODA_DATA__, pages:window.__pages}));
    console.log(JSON.stringify(info,null,1));
    console.log(errs.length?('ERRORS:\n'+errs.join('\n')):'no console/page errors');
    await browser.close(); srv.close(); process.exit(errs.length?1:0);
  }

  if(mode==='preview'){
    const out=path.join(DIR,'preview'); fs.mkdirSync(out,{recursive:true});
    let times=process.argv.slice(3).map(Number);
    if(!times.length){
      const marks=await page.evaluate(()=>window.__filmDuration);
      // the v3 beats: gap · retrieval · the three rows · each term · the reveal · the chain
      const step=Number(process.env.STEP||2.5); for(let x=0.5;x<marks;x+=step)times.push(+x.toFixed(2));
    }
    for(const t of times){
      await page.evaluate(tt=>window.__cap(tt),t);
      await page.evaluate(()=>new Promise(r=>requestAnimationFrame(()=>r())));
      const nm=path.join(out,`t${String(t.toFixed(1)).padStart(6,'0')}.png`);
      await page.screenshot({path:nm});
      console.log('  wrote',nm);
    }
  } else {
    const fps=Number(process.argv[3]||30);
    const dur=await page.evaluate(()=>window.__filmDuration);
    const N=Math.ceil(dur*fps);
    const out=path.join(DIR,'frames');
    fs.rmSync(out,{recursive:true,force:true}); fs.mkdirSync(out);
    console.log(`rendering ${N} frames @ ${fps}fps (${dur}s) ...`);
    // a frame depends only on its time, so each browser takes its own stretch of the film
    const t0=Date.now(), n=Math.max(1,Number(process.argv[4]||4)); let done=0;
    await Promise.all(Array.from({length:n},async(_,k)=>{
      const w=k?await open():{browser,page};
      for(let f=Math.floor(N*k/n);f<Math.floor(N*(k+1)/n);f++){
        await w.page.evaluate(tt=>window.__cap(tt),f/fps);
        await w.page.screenshot({path:path.join(out,String(f).padStart(5,'0')+'.png')});
        if(++done%600===0){const el=(Date.now()-t0)/1000;
          console.log(`  ${done}/${N}  ${(done/el).toFixed(1)} fps  ${el.toFixed(0)}s`);}
      }
      if(k) await w.browser.close();
    }));
    const cues=await page.evaluate(()=>({audio:window.AUDIO_CUES,sfx:window.SFX_CUES,
                                         dur:window.__filmDuration,fps:0}));
    cues.fps=fps;
    fs.writeFileSync(path.join(DIR,'audio_cues.json'),JSON.stringify(cues,null,1));
    console.log(`wrote audio_cues.json (${cues.audio.length} music cues, ${cues.sfx.length} sfx)`);
    if(errs.length){console.log('ERRORS during render:\n'+errs.join('\n'));}
  }
  await browser.close(); srv.close();
  console.log('done');
})().catch(e=>{console.error(e);process.exit(1);});
