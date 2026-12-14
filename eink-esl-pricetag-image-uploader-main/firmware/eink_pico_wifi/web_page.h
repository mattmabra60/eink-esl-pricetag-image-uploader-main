#pragma once

// The UI is served from flash. Image decoding, scaling, palette conversion,
// and packing happen in the browser, not on the Pico W.
const char WEB_PAGE[] = R"rawliteral(<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>ESL Pico W</title>
<style>
:root{color-scheme:dark;--bg:#111827;--card:#1f2937;--line:#374151;--text:#f3f4f6;--muted:#9ca3af;--accent:#7dd3fc;--danger:#fca5a5}
*{box-sizing:border-box}body{margin:0;background:var(--bg);color:var(--text);font:16px system-ui,sans-serif}main{max-width:900px;margin:auto;padding:24px}h1{margin:0 0 4px;font-size:1.7rem}h2{font-size:1.05rem;margin:0 0 12px}p{color:var(--muted);line-height:1.45}.grid{display:grid;grid-template-columns:minmax(280px,1fr) minmax(280px,1fr);gap:18px;margin-top:18px}.card{background:var(--card);border:1px solid var(--line);border-radius:12px;padding:18px}label{display:block;margin:12px 0 6px;color:var(--muted)}input[type=file],input[type=text],select{width:100%;padding:10px;border:1px solid var(--line);border-radius:7px;background:#111827;color:var(--text)}input[type=range]{width:100%}button{border:0;border-radius:7px;padding:10px 14px;background:var(--accent);color:#082f49;font-weight:700;cursor:pointer;margin:6px 4px 0 0}button.secondary{background:#4b5563;color:var(--text)}button:disabled{opacity:.45;cursor:not-allowed}canvas{width:100%;image-rendering:pixelated;background:#fff;border-radius:6px;border:1px solid #6b7280}.status{padding:10px;border-radius:7px;background:#0f172a;border:1px solid var(--line);margin-top:12px}.warn{border-color:#92400e;background:#451a03;color:#fed7aa}.ok{color:#bbf7d0}.small{font-size:.86rem}.actions{margin-top:12px}.pill{display:inline-block;padding:3px 8px;border-radius:99px;background:#374151;color:var(--muted);font-size:.8rem}.row{display:flex;gap:10px;align-items:center}.row label{margin:0;flex:1}.error{color:var(--danger)}@media(max-width:700px){main{padding:14px}.grid{grid-template-columns:1fr}}
</style>
</head>
<body>
<main>
<h1>ESL Pico W</h1>
<div class="pill">Wi-Fi display controller</div>
<p>Choose an image or make a simple label. The browser prepares the 248×128 BWRY frame and sends it directly to the Pico W.</p>
<div id="status" class="status">Checking connection…</div>
<div class="status warn small"><strong>Hardware safety:</strong> this page sends only the validated Unmarked 2.06&quot; BWRY 0902 OTP profile. Do not send to a different panel or cycle through profiles.</div>
<div class="grid">
<section class="card">
<h2>Artwork</h2>
<label for="file">Image file</label>
<input id="file" type="file" accept="image/png,image/jpeg,image/gif,image/bmp">
<div class="row"><label for="fit">Image fit</label><select id="fit"><option value="contain">Contain</option><option value="cover">Fill</option></select></div>
<div class="row"><label for="dither">Color rendering</label><select id="dither"><option value="fs">High detail (error diffusion)</option><option value="ordered">Fine texture (ordered)</option><option value="none">Flat palette</option></select></div>
<label for="text">Optional text overlay</label>
<input id="text" type="text" placeholder="ART / NO. 01">
<div class="row"><label for="fontSize">Text size <output id="fontOut">24</output></label><input id="fontSize" type="range" min="10" max="80" value="24"></div>
<div class="row"><label for="textColor">Text color</label><select id="textColor"><option value="black">Black</option><option value="red">Red</option><option value="yellow">Yellow</option></select></div>
<div class="actions"><button class="secondary" data-pattern="white">White</button><button class="secondary" data-pattern="black">Black</button><button class="secondary" data-pattern="red">Red</button><button class="secondary" data-pattern="yellow">Yellow</button><button class="secondary" data-pattern="border">Border</button></div>
</section>
<section class="card">
<h2>Preview</h2>
<canvas id="preview" width="248" height="128"></canvas>
<p class="small">The preview is shown in the panel's natural landscape orientation. The wire rotation and 2-row controller offset are added when you send.</p>
<label><input id="confirm" type="checkbox"> I confirmed the HAT is set to <strong>A / 3R</strong>, <strong>0 / 4-line SPI</strong>, and the panel is the unmarked 0902 BWRY profile.</label>
<button id="send" disabled>Send to display</button>
<div id="message" class="status small">No frame sent yet.</div>
</section>
</div>
</main>
<script>
const W=248,H=128,WW=128,WH=248,IMAGE=WW*WH/4,OTP=new Uint8Array([165,5,2,5,8,11,15,19,24,29,34,127,127,127,127,127,127,127,0,1,19,254,149,178,3,175,212,191,63,239,254,252,251,247,239,221,31,59,118,254,189,249,243,231,223,31,127,255]);
const canvas=document.getElementById('preview'),ctx=canvas.getContext('2d',{willReadFrequently:true});
const file=document.getElementById('file'),text=document.getElementById('text'),fit=document.getElementById('fit'),dither=document.getElementById('dither'),fontSize=document.getElementById('fontSize'),fontOut=document.getElementById('fontOut'),textColor=document.getElementById('textColor'),confirmBox=document.getElementById('confirm'),send=document.getElementById('send'),message=document.getElementById('message'),statusBox=document.getElementById('status');
let source=null,pattern='white';
function fill(c){ctx.fillStyle=c;ctx.fillRect(0,0,W,H)}
function redraw(){
  fill(pattern==='black'?'#000':pattern==='red'?'#d20000':pattern==='yellow'?'#f5cd00':'#fff');
  if(source && pattern==='image'){
    ctx.imageSmoothingEnabled=true;ctx.imageSmoothingQuality='high';
    const scale=fit.value==='cover'?Math.max(W/source.width,H/source.height):Math.min(W/source.width,H/source.height);
    const dw=source.width*scale,dh=source.height*scale;
    ctx.drawImage(source,(W-dw)/2,(H-dh)/2,dw,dh);
  }
  if(pattern==='border'){ctx.strokeStyle='#000';ctx.lineWidth=2;ctx.strokeRect(1,1,W-2,H-2)}
  if(text.value){ctx.fillStyle=textColor.value==='red'?'#d20000':textColor.value==='yellow'?'#f5cd00':'#000';ctx.font='700 '+fontSize.value+'px system-ui,sans-serif';ctx.textAlign='center';ctx.textBaseline='middle';ctx.fillText(text.value,W/2,H/2,W-12)}
}
const PALETTE=[[0,0,0],[255,255,255],[245,205,0],[210,0,0]];
const PALETTE_LAB=PALETTE.map(rgbToLab);
function rgbToLab(rgb){
  let r=rgb[0]/255,g=rgb[1]/255,b=rgb[2]/255;
  r=r<=.04045?r/12.92:((r+.055)/1.055)**2.4;g=g<=.04045?g/12.92:((g+.055)/1.055)**2.4;b=b<=.04045?b/12.92:((b+.055)/1.055)**2.4;
  const x=(r*.4124+g*.3576+b*.1805)/.95047,y=r*.2126+g*.7152+b*.0722,z=(r*.0193+g*.1192+b*.9505)/1.08883;
  const f=v=>v>.008856?v**(1/3):(7.787*v)+(16/116);
  return [116*f(y)-16,500*(f(x)-f(y)),200*(f(y)-f(z))];
}
function nearestColor(r,g,b){
  const lab=rgbToLab([r,g,b]);let best=1,bestD=Infinity;
  for(let i=0;i<4;i++){const d=(lab[0]-PALETTE_LAB[i][0])**2+(lab[1]-PALETTE_LAB[i][1])**2+(lab[2]-PALETTE_LAB[i][2])**2;if(d<bestD){bestD=d;best=i}}
  return best;
}
function pack(){
  const pixels=ctx.getImageData(0,0,W,H).data,work=new Float32Array(WW*WH*3),image=new Uint8Array(IMAGE);
  for(let wireY=0;wireY<WH;wireY++)for(let wireX=0;wireX<WW;wireX++){
    const srcX=247-wireY,srcY=127-wireX,pi=(srcY*W+srcX)*4,wi=(wireY*WW+wireX)*3;
    work[wi]=pixels[pi];work[wi+1]=pixels[pi+1];work[wi+2]=pixels[pi+2];
  }
  const diffuse=dither.value==='fs',ordered=dither.value==='ordered',matrix=[[0,8,2,10],[12,4,14,6],[3,11,1,9],[15,7,13,5]];
  for(let y=0;y<WH;y++){
    const reverse=(y&1)!==0,start=reverse?WW-1:0,end=reverse?-1:WW,step=reverse?-1:1;
    for(let x=start;x!==end;x+=step){
      const wi=(y*WW+x)*3,offset=ordered?((matrix[y&3][x&3]-7.5)*3):0;
      const r=Math.max(0,Math.min(255,work[wi]+offset)),g=Math.max(0,Math.min(255,work[wi+1]+offset)),b=Math.max(0,Math.min(255,work[wi+2]+offset));
      const code=nearestColor(r,g,b),color=PALETTE[code];image[y*(WW/4)+(x>>2)]|=code<<(6-2*(x&3));
      if(diffuse){const er=r-color[0],eg=g-color[1],eb=b-color[2],add=(xx,yy,weight)=>{if(xx>=0&&xx<WW&&yy<WH){const ni=(yy*WW+xx)*3;work[ni]+=er*weight;work[ni+1]+=eg*weight;work[ni+2]+=eb*weight}};add(x+step,y,7/16);add(x-step,y+1,3/16);add(x,y+1,5/16);add(x+step,y+1,1/16)}
    }
  }
  const frame=new Uint8Array(56+IMAGE);frame.set(OTP);frame[48]=1;frame.set([0,128,0,248],49);frame.set([23,105],53);frame[55]=0x81;frame.set(image,56);return frame;
}
function say(textValue,kind){message.textContent=textValue;message.className='status small '+(kind||'')}
file.addEventListener('change',()=>{const selected=file.files[0];if(!selected)return;const reader=new FileReader();reader.onload=()=>{const img=new Image();img.onload=()=>{source=img;pattern='image';redraw()};img.src=reader.result};reader.readAsDataURL(selected)});
[text,fit,dither,fontSize,textColor].forEach(el=>el.addEventListener('input',()=>{if(el===fontSize)fontOut.textContent=fontSize.value;if(el!==text&&el!==fontSize&&el!==textColor&&el!==fit&&el!==dither)pattern='image';redraw()}));
document.querySelectorAll('[data-pattern]').forEach(button=>button.addEventListener('click',()=>{pattern=button.dataset.pattern;redraw()}));
confirmBox.addEventListener('change',()=>send.disabled=!confirmBox.checked);
send.addEventListener('click',async()=>{send.disabled=true;say('Sending frame. A full refresh can take about 25 seconds…');try{const response=await fetch('/api/display',{method:'POST',headers:{'Content-Type':'application/octet-stream'},body:pack()});const result=await response.json();if(!response.ok)throw new Error(result.error||'Pico rejected the frame');say(result.message||'Refresh completed','ok')}catch(error){say(error.message,'error')}finally{send.disabled=!confirmBox.checked}});
async function refreshStatus(){try{const result=await (await fetch('/api/status',{cache:'no-store'})).json();statusBox.innerHTML='<strong>Connected</strong> · '+result.mode+' · http://'+result.ip+'/ · '+result.profile+(result.busy?' · refreshing':'')}catch(error){statusBox.textContent='Pico status unavailable';statusBox.className='status error'}}
pattern='white';redraw();refreshStatus();setInterval(refreshStatus,5000);
</script>
</body>
</html>)rawliteral";

