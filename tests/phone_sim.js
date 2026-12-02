// The phone page's playback, simulated: web/phone.html's audio core fed by a steady and a bursty WiFi.
const fs=require('fs'), nodeProc=require('process');const html=fs.readFileSync(require('path').join(__dirname,'..','web','phone.html'),'utf8');
let js=html.split('<script>')[1].split('</script>')[0];
// pull out the audio core: from "var CAP" to before "function connect"
const core=js.slice(js.indexOf('var CAP'), js.indexOf('function connect'));
const $=()=>({style:{},textContent:'',className:''});
const ctx={sampleRate:48000};
eval(core);
// source: 440 Hz sine at 44100, sent in bursts: every 'burst' ms
function run(burstMs, jitterMs, secs){
  let t=0, sent=0, phase=0, maxJump=0, last=0, out=[];
  const srcRate=44100, blk=4096, blockSec=blk/ctx.sampleRate;
  let nextArrival=0;
  for(let now=0; now<secs; now+=blockSec){
    while(nextArrival<=now){ // a burst arrives with all audio up to its send time
      const upto=Math.floor((nextArrival)*srcRate);
      const n=upto-sent; if(n>0){const b=new ArrayBuffer(4+n*4);new DataView(b).setInt32(0,srcRate,true);const s=new Int16Array(b,4);
        for(let i=0;i<n;i++){const v=Math.round(Math.sin(2*Math.PI*440*(sent+i)/srcRate)*16000);s[2*i]=v;s[2*i+1]=v;} onAudio(b); sent=upto;}
      nextArrival+=burstMs/1000+ (Math.random()*jitterMs/1000);
    }
    const L=new Float32Array(blk),R=new Float32Array(blk);
    process({outputBuffer:{getChannelData:c=>c?R:L}});
    if(now>3) for(let i=0;i<blk;i++){maxJump=Math.max(maxJump,Math.abs(L[i]-last));last=L[i];}
    else last=L[blk-1];
  }
  return {drops, TARGET:TARGET.toFixed(2), maxJump:maxJump.toFixed(4)};
}
console.log('steady 10ms:', run(10,0,30));
drops=0; TARGET=0.25;
console.log('bursty 300ms+jitter:', run(300,200,60));
// the checks: a steady network plays without a dropout; a bursty one may drop out a few times while the buffer
// grows, but never clicks (no sample-to-sample jump beyond the sine's own)
drops=0; TARGET=0.25; rpos=wpos; buffering=true; gainNow=0;
const a=run(10,0,30); drops=0; TARGET=0.25;
const b=run(300,200,60);
const ok=a.drops==0 && +a.maxJump<0.03 && +b.maxJump<0.03 && b.drops<=6;
console.log(ok?'all good':'FAILED'); nodeProc.exit(ok?0:1);
