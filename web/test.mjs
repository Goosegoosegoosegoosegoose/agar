// Plays with a built page as a person would, with a grid, a synth and a keyboard that are made up.
// Usage: node web/test.mjs /full/path/index.html. Needs playwright; NODE_MODULES says where it is, if not here.
import { createRequire } from 'module'; import fs from 'fs'; import os from 'os';
const require=createRequire((process.env.NODE_MODULES||process.cwd())+'/'); const {chromium}=require('playwright'); const PAGE='file://'+process.argv[2]; let bad=0;
const b=await chromium.launch({args:['--autoplay-policy=no-user-gesture-required']}); const c=await b.newContext({viewport:{width:1100,height:900},acceptDownloads:true}); 
await c.addInitScript(()=>{ // a grid with Petri's script, a synth, a keyboard
  const sent=window.sent={grid:[],synth:[]}; const port=(name,to)=>({name,manufacturer:'',send(m){ to.push([...m]); if(name.startsWith('iii')) for(let i=0;i<m.length;i+=3){ if(m[i]===0xAE&&m[i+1]===3) !window.unplugged&&setTimeout(()=>window.fromGrid([0xAE,3,66]),5); if(m[i]===0xAE&&m[i+1]===4&&!window.unplugged) setTimeout(()=>window.fromGrid([0xAE,4,m[i+2]]),5);} }});
  const inGrid={name:'iii grid',manufacturer:'x'}, inKeys={name:'Keyboard',manufacturer:''}; window.fromGrid=d=>inGrid.onmidimessage&&inGrid.onmidimessage({data:new Uint8Array(d)}); window.fromKeys=d=>inKeys.onmidimessage&&inKeys.onmidimessage({data:new Uint8Array(d)});
  // an instrument with lights: CC 20 column, 21 row, 22 color, and it answers when it is asked for a setting (NRPN 299)
  const inPads={name:'LinnStrument MIDI',manufacturer:''}, cc={}; window.board={}; window.settings={36:5,136:5,272:200}; const pads={name:'LinnStrument MIDI',manufacturer:'',send(m){ for(let i=0;i<m.length;i+=3){ cc[m[i+1]]=m[i+2]; if(m[i+1]===22) board[cc[21]*25+cc[20]-1]=m[i+2];
    if(m[i+1]===38&&cc[99]===2&&cc[98]===43){ const k=cc[6]<<7|cc[38], v=settings[k]; if(v!==undefined) setTimeout(()=>{ for(const d of [[99,k>>7],[98,k&127],[6,v>>7],[38,v&127],[101,127],[100,127]]) inPads.onmidimessage&&inPads.onmidimessage({data:new Uint8Array([0xB0,...d])}); },3); } } }};
  navigator.requestMIDIAccess=async()=>({inputs:new Map([['a',inGrid],['b',inKeys],['e',inPads]]),outputs:new Map([['c',port('iii grid',sent.grid)],['d',port('Synth',sent.synth)],['f',pads]])});
});
const p=await c.newPage(); p.on('pageerror',e=>console.log('ERROR',e.stack||e)); p.on('console',m=>m.type()==='error'&&console.log('console',m.text()));
const ok=(what,is,more='')=>{ if(!is) bad++; console.log(is?'ok  ':'FAIL',what,more); };
await p.goto(PAGE); await p.waitForFunction(()=>window.petri); await p.waitForTimeout(300);
const ev=f=>p.evaluate(f), wait=ms=>p.waitForTimeout(ms);
// space plays, also after a button was clicked
await p.locator('#b-songs').click(); await p.keyboard.press('Space'); await wait(300); ok('space plays', await ev(()=>petri.P.web_running()===1)); await p.keyboard.press('Space'); await wait(200); ok('and stops', await ev(()=>petri.P.web_running()===0)); await wait(500); ok('nothing hangs', await ev(()=>petri.sound.voices.length===0));
// a click on the board: the Scale key, then root D
const at=async k=>ev(k=>0); const box=await ev(()=>{const r=document.getElementById('grid').getBoundingClientRect(); return [r.left+scrollX,r.top+scrollY,r.width,r.height]});
await p.locator('#grid').scrollIntoViewIfNeeded(); const g=async(k,o={})=>{ await p.locator('#grid').click({position:{x:(k%16+.5)*box[2]/16,y:((k>>4)+.5)*box[3]/8},...o}); await wait(150); };
await g(80+13); await g(16+2); ok('new key by clicks', (await ev(()=>petri.words.detail)).includes('is now D'), await ev(()=>petri.words.detail));
// shift keeps a key down: Clear + Scale brings the root back
await p.keyboard.down('Shift'); await g(117); await g(80+13); await p.keyboard.up('Shift'); await wait(200); ok('shift holds Clear, Scale goes back', /round 1|track 5/.test(await ev(()=>petri.store())) && !(await ev(()=>petri.store().split('track 5')[1].split('track 6')[0])).includes('root'), await ev(()=>[petri.words.title,petri.words.detail].join(' | ')));
await g(121); ok('undo', (await ev(()=>petri.words.title)).length>0 && (await ev(()=>petri.store().split('track 5')[1].split('track 6')[0])).includes('root 2'), await ev(()=>petri.words.title));
// the map, by clicks on the grid and in the window: a page with its list, back, and a question by ear
await ev(()=>petri.P.web_do(32,1<<8)); await wait(250); ok('the map opens', await ev(()=>petri.page==='MAP'), await ev(()=>petri.words.title));
await g(4); await g(2); ok('a page, two clicks away', await ev(()=>petri.page==='LEARN' && petri.state.mode===2), await ev(()=>petri.state.title));
const list=await ev(()=>[...document.querySelectorAll('#pages .row')].map(b=>b.textContent)); ok('what else there is on it', list.length===12 && list.some(t=>t.includes('Which scale?')), list.join(', '));
await p.locator('#pages .row').first().click(); await wait(250); ok('back to the map', await ev(()=>petri.page==='MAP'));
{ const b=await p.locator('#board').boundingBox(), hear=await ev(()=>{ petri.P.web_do(32,7<<8|1); return 1; }); await wait(3200); ok('a question by ear', hear && await ev(()=>petri.page==='MAP' && petri.words.title==='Which interval?'), await ev(()=>petri.words.title+' '+petri.words.detail));
  for(const k of [3,5,7,13]) { await p.locator('#board').click({position:{x:(k+1)*b.width/16,y:b.height*.36}}); await wait(300); if(/^Yes/.test(await ev(()=>petri.words.detail))) break; } if(!/^Yes/.test(await ev(()=>petri.words.detail))) await g(51); ok('answered in the window', /^Yes, (Major 3rd|Minor 3rd|Perfect 4th|Perfect 5th|Octave)/.test(await ev(()=>petri.words.detail)), await ev(()=>petri.words.detail)); await ev(()=>petri.P.web_do(32,0)); await wait(200); }
// name it and build it, on the keys and on the staff
await ev(()=>petri.P.web_do(32,8<<8|4)); await wait(250); ok('a chord to name', await ev(()=>petri.page==='MAP' && petri.words.title==='Which chord is this?'), await ev(()=>petri.words.detail));
{ const b=await p.locator('#board').boundingBox(), shapes=()=>ev(()=>{ let n=0; const s=petri.P.web_ink(), v=new DataView(petri.P.memory.buffer), one=(petri.P.web_points()-s)/1000|0; for(let i=0;i<petri.P.web_inks();i++) if(v.getUint8(s+i*one)===3) n++; return n; }), before=await shapes();
  await g(92); await wait(200); ok('on the staff', await shapes()>before+3 && await ev(()=>petri.words.detail==='It is written below'), before+' and '+await shapes()+' shapes'); await g(92);
  for(let i=0;i<16;i++) { await g(48+i*2); if(/^Yes/.test(await ev(()=>petri.words.detail))) break; } ok('named on the grid', /^Yes, [A-G][#b]? (major|minor|diminished|augmented)$/.test(await ev(()=>petri.words.detail)), await ev(()=>petri.words.detail)); }
await ev(()=>petri.P.web_do(32,9<<8|7)); await wait(250); ok('a rhythm to build', await ev(()=>/^Tap 1/.test(petri.words.title)), await ev(()=>petri.words.title));
for(let i=0;i<8;i++) await g(i*2); ok('built', await ev(()=>/^Yes/.test(petri.words.detail)), await ev(()=>petri.words.detail));
// games: catch three notes, and land on a chord
await ev(()=>petri.P.web_do(32,10<<8)); await wait(250); let caught=0;
for(let i=0;i<3;i++) { const pc={C:0,D:2,E:4,F:5,G:7,A:9,B:11}[await ev(()=>petri.words.title)]; let k=0; while((30+5*(7-(k>>4))+k%16)%12!==pc) k++; await g(k); await wait(120); caught+=await ev(()=>/^Yes/.test(petri.words.detail)); await wait(700); }
ok('three notes caught', caught===3, caught); await ev(()=>petri.P.web_do(32,10<<8|5)); await wait(300); ok('chords to land on', await ev(()=>/^Land on it, in/.test(petri.words.title)), await ev(()=>petri.words.title));
await ev(()=>petri.P.web_do(32,2<<8|61)); await wait(300); ok('a page with a staff', await ev(()=>petri.page==='MAP' && petri.words.title.startsWith('The staff')), await ev(()=>petri.words.title)); await ev(()=>petri.P.web_do(32,0)); await wait(200);
// Train: a day of a course, its parts, the end of it. And a race, and Look up
await ev(()=>petri.P.web_do(32,1<<8)); await wait(200); await p.evaluate(()=>scrollTo(0,0)); await p.locator('#tabs button').nth(2).click(); await wait(250); ok('Train opens', await ev(()=>petri.page==='MAP' && petri.words.title==='Train'), await ev(()=>petri.words.title)); await p.locator('#grid').scrollIntoViewIfNeeded();
await g(16); ok('a day by ear', await ev(()=>/^Which note/.test(petri.words.title)||petri.words.title==='Listen'), await ev(()=>petri.words.title)); let parts=0; for(let i=0;i<120;i++) { const t=await ev(()=>petri.words.title); if(/^Part \d is done/.test(t)) parts++; if(/^Ear, day 1 is done/.test(t)) break; await ev(()=>{petri.P.web_key(114,1);}); await wait(25); await ev(()=>{petri.P.web_key(114,0);}); await wait(35); }
ok('to its end', parts===3 && await ev(()=>/right at once. Then day 2/.test(petri.words.detail)), parts+' '+await ev(()=>petri.words.title+' '+petri.words.detail)); await ev(()=>petri.P.web_do(32,33<<8)); await wait(250); ok('a race waits', await ev(()=>petri.page==='LEARN' && petri.state.mode===4), await ev(()=>petri.words.title));
await p.evaluate(()=>scrollTo(0,0)); await p.locator('#tabs button').nth(3).click(); await wait(250); ok('Look up', await ev(()=>petri.page==='FACTS'), await ev(()=>petri.page)); await ev(()=>petri.P.web_do(32,0)); await wait(200);
// help
await p.evaluate(()=>scrollTo(0,0)); await p.locator('#help').click(); await wait(200); ok('help opens', await ev(()=>petri.page==='HELP')); await p.locator('#help').click(); await wait(200); ok('help closes', await ev(()=>petri.page!=='HELP'));
// MIDI
await p.locator('#b-midi').click(); await p.getByRole('button',{name:'Connect MIDI'}).click(); await wait(900);
ok('grid found', (await ev(()=>document.getElementById('status').textContent)).includes('Grid connected'), await ev(()=>document.getElementById('status').textContent));
ok('lights sent', await ev(()=>sent.grid.flat().filter((v,i,a)=>i%3===0&&v===0xAF).length>=100)); ok('ends with show', await ev(()=>sent.grid.some(m=>{for(let i=0;i<m.length;i+=3) if(m[i]===0xAE&&m[i+1]===1) return true;})));
await ev(()=>{fromGrid([0xAD,122,127]);}); await wait(60); await ev(()=>fromGrid([0xAD,122,0])); await wait(80); await ev(()=>{fromGrid([0xAD,123,127]);}); await wait(60); await ev(()=>fromGrid([0xAD,123,0])); await wait(250); ok('grid key opens Biblion', await ev(()=>petri.page==='ROLL'), await ev(()=>petri.page));
await p.getByLabel('Notes to').selectOption('Synth'); await p.getByLabel('Record from').selectOption('Keyboard'); await wait(100);
await p.keyboard.press('Space'); await wait(1500); ok('synth gets notes', await ev(()=>sent.synth.filter(m=>m[0]>>4===9).length>5), await ev(()=>sent.synth.length)); await p.keyboard.press('Space'); await wait(200);
await ev(()=>sent.synth.length=0); await ev(()=>fromKeys([0x90,64,100])); await wait(150); await ev(()=>fromKeys([0x80,64,0])); await wait(150); ok('keyboard plays the track', await ev(()=>sent.synth.some(m=>m[0]>>4===9&&m[1]===64)), JSON.stringify(await ev(()=>sent.synth)));
ok('and ends', await ev(()=>sent.synth.some(m=>m[0]>>4===8&&m[1]===64)));
// the lights of the pads: every pad has the color of its note, also an octave higher, and gives it back
const right=octave=>p.evaluate(o=>{ const a=petri.P.web_pads_want(), all=new Uint8Array(petri.P.memory.buffer,a,128); let n=0; for(let r=0;r<8;r++) for(let c=0;c<25;c++) if(board[r*25+c]!==all[30+5*r+c+12*o]) n++; return n; },octave);
ok('pads stay as they are until asked', await ev(()=>Object.keys(board).length===0)); await p.getByRole('button',{name:'Light up its pads'}).click(); await wait(1500); ok('pads have the scale', await right(0)===0, await right(0)); await ev(()=>{settings[36]=6}); await wait(2500); ok('an octave higher too', await right(1)===0, await right(1));
await ev(()=>sent.synth.length=0); await wait(600); ok('its answers never reach the synth', await ev(()=>sent.synth.length===0)); await p.getByRole('button',{name:'Light up its pads'}).click(); await wait(300); ok('pads have their own lights again', await ev(()=>Object.values(board).every(v=>v===0)));
await p.locator('#tabs button').nth(2).click(); await p.keyboard.press('Space'); await wait(3400); await ev(()=>fromKeys([0x90,65,100])); await wait(300); await ev(()=>fromKeys([0x80,65,0])); await wait(200); await p.locator('#tabs button').nth(2).click(); await p.keyboard.press('Space'); await wait(300); ok('recorded into Biblion', /notes 1 65|notes \d .*\b65\b/.test(await ev(()=>petri.store().split('track 5')[1].split('track 6')[0])), await ev(()=>petri.words.title));
await ev(()=>window.unplugged=true); await wait(4600); ok('grid unplugged is noticed', !(await ev(()=>document.getElementById('status').textContent)).includes('Grid connected'));
// the sound models: chosen, heard, shaped, and nothing hangs
await p.locator('#b-sound').click(); const kits=p.getByLabel('Sound of track 1',{exact:true}); ok('22 models to choose', await kits.locator('optgroup').nth(0).locator('option').count()+await kits.locator('optgroup').nth(1).locator('option').count()===22);
await kits.selectOption('Filter'); await wait(500); ok('a model plays when it is chosen', await ev(()=>petri.sound.sounding>0), await ev(()=>petri.sound.node&&petri.sound.node.constructor.name));
await ev(()=>{ const r=document.querySelector('[aria-label="Timbre of track 1"]'); r.value=80; r.dispatchEvent(new Event('input')); }); await wait(4000); ok('and ends', await ev(()=>petri.sound.sounding===0)); ok('the slider is in the song', (await ev(()=>petri.store())).includes('timbre 80'));
await ev(()=>{petri.P.web_key(122,1); petri.tick(); petri.P.web_key(122,0); petri.tick(); petri.P.web_key(103,1); petri.tick(); petri.P.web_key(103,0);}); await wait(200); ok('the Sound key opens its page', (await ev(()=>petri.words.title)).endsWith(': Usual')||(await ev(()=>petri.words.title)).endsWith(': Filter'), await ev(()=>petri.words.title)); await ev(()=>{petri.P.web_key(14,1); petri.tick(); petri.P.web_key(14,0);}); await wait(400); ok('a sound chosen there', await ev(()=>petri.sound.tracks[petri.P.web_track()][0]===14)&&(await ev(()=>petri.sound.sounding>0))); await ev(()=>{petri.P.web_key(103,1); petri.tick(); petri.P.web_key(103,0);}); await wait(200);
// a track on two channels sounds once
{ const n=await ev(async()=>{ const s=petri.sound, tell=s.tell; let n=0; s.tell=m=>{ if(m[1]==='voices_midi'&&m[4]>>4===9) n++; tell(m); }; const was=s.tracks[0].slice(); for(const ch of [0,1,2]) s.midi(s.ctx.currentTime,0,0,0x90|(was[9]-1+ch)%16,60,90); for(const ch of [0,1,2]) s.midi(s.ctx.currentTime+.05,0,0,0x80|(was[9]-1+ch)%16,60,0); s.tell=tell; return n; }); ok('one voice for extra channels', n===1, n); await wait(1500); }
// save, open, come back
const song=await ev(()=>petri.store()); const [d]=await Promise.all([p.waitForEvent('download'),(async()=>{await p.locator('#b-songs').click(); await p.getByRole('button',{name:'Save to a file'}).click();})()]); const file=os.tmpdir()+'/petri-saved.txt'; await d.saveAs(file); ok('file has the song', fs.readFileSync(file,'utf8').endsWith(song), fs.readFileSync(file,'utf8').slice(0,20).replace(/\n/g,'/'));
await p.getByRole('button',{name:'Empty song'}).click(); await wait(200); ok('empty song', await ev(()=>petri.store().length<400), await ev(()=>petri.store().length)); await p.locator('input[type=file]').setInputFiles(file); await wait(300); ok('opened again', await ev(s=>0)===0 && (await ev(()=>petri.store()))===song);
await p.locator('input[type=file]').setInputFiles({name:'x.txt',mimeType:'text/plain',buffer:Buffer.from('hello')}); await wait(200); ok('no song, no change', (await ev(()=>document.getElementById('note').textContent)).includes('not a song') && (await ev(()=>petri.store()))===song);
await ev(()=>dispatchEvent(new Event('pagehide'))); await p.reload(); await p.waitForFunction(()=>window.petri); await wait(500); ok('kept after a reload', (await ev(()=>petri.store()))===song); ok('and the shape of the sound', await ev(()=>petri.sound.tracks[0][0]===1&&petri.sound.tracks[0][2]===80));
// every page: no word of AUM or the iPad
const words=await ev(async()=>{ const q=petri, bad=new Set(), seen=new Set(), fill=CanvasRenderingContext2D.prototype.fillText; let all=0; CanvasRenderingContext2D.prototype.fillText=function(t,...a){ all++; if(/AUM|iPad|AltStore/.test(t)) bad.add(t); return fill.call(this,t,...a); };
  const nap=ms=>new Promise(r=>setTimeout(r,ms)); const key=async k=>{ q.P.web_key(k,1); q.tick(); await nap(12); q.P.web_key(k,0); q.tick(); await nap(12); q.look(); if(/AUM|iPad|AltStore/.test(q.words.title+q.words.detail)) bad.add(q.words.title+' | '+q.words.detail); };
  for(const m of [122,123,124]) { await key(m); for(let k=80;k<128;k++){ if(k===113) continue; await key(k); seen.add(q.page); if(k>=112) await key(m);} }
  await key(122); await key(113); for(let k=0;k<128;k++) { if(k===113) continue; await key(k);} seen.add(q.page); for(const x of [[100,20]]) ; await key(113); await nap(100);
  await key(124); q.P.web_do(32,1<<8); await nap(60); q.look(); await nap(40); for(let i=0;i<57;i++){ q.P.web_do(32,2<<8|i); await nap(25); q.look(); if(/AUM|iPad|AltStore/.test(document.getElementById('lesson').textContent)) bad.add(document.getElementById('lesson').textContent.match(/.{0,40}(AUM|iPad|AltStore).{0,30}/)[0]); }
  return {bad:[...bad],seen:[...seen],all}; });
ok('no word of the iPad', !words.bad.length, JSON.stringify(words));
await b.close(); process.exit(bad?1:0);
