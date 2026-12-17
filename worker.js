importScripts('engine.js?v=32');const ready=Engine({locateFile:p=>p+'?v=32'});let key='';onmessage=async({data:d})=>{try{const m=await ready;if(d.season7||d.search)return runBatch(m,d);if(d.verify){const s=BigInt.asUintN(64,BigInt(d.seed));m._init(0,Number(s&4294967295n),Number(s>>32n));key='';const score=m._verify_biomes(d.radius,+d.underground);postMessage({verified:true,total:score>>8,found:score&255});return;}if(d.histogram){const s=BigInt.asUintN(64,BigInt(d.seed));m._init(0,Number(s&4294967295n),Number(s>>32n));key='';const p=m._biome_histogram(d.radius,+d.underground)>>2;postMessage({histogram:Array.from(m.HEAP32.slice(p,p+512))});return;}const k=d.seed+':'+d.dim;if(k!==key){const s=BigInt.asUintN(64,BigInt(d.seed));m._init(d.dim,Number(s&4294967295n),Number(s>>32n));key=k;}if(d.structures){const points=[];for(const type of d.types){const p=m._structure_points(type,d.x0,d.z0,d.x1,d.z1)>>2;const n=m.HEAP32[p];for(let i=0;i<n;i++)points.push([type,m.HEAP32[p+1+i*2],m.HEAP32[p+2+i*2]]);}postMessage({structures:true,id:d.id,requestKey:d.requestKey,points});return;}if(d.border>0&&(d.x*d.scale< -d.border||d.z*d.scale< -d.border||(d.x+d.sw-1)*d.scale>=d.border||(d.z+d.sh-1)*d.scale>=d.border))throw Error('Out-of-border tile rejected');const p=m._tile(d.x,d.z,d.scale,d.y,d.sw,d.sh,+d.underground);if(!p)throw Error('Generation failed');const rgba=m.HEAPU8.slice(p,p+d.sw*d.sh*4);const biomes=m.HEAPU8.slice(p+d.sw*d.sh*4,p+d.sw*d.sh*5);let heights=null;if(d.terrain&&d.dim===0){const p=m._terrain_height(d.x,d.z,d.scale,d.sw,d.sh)>>2;if(p)heights=m.HEAPF32.slice(p,p+d.sw*d.sh);}postMessage({...d,rgba,biomes,heights},heights?[rgba.buffer,biomes.buffer,heights.buffer]:[rgba.buffer,biomes.buffer]);}catch(e){postMessage({error:String(e),id:d.id,k:d.k});}};

// Generate full-width signed seeds in the worker. Only send matches and counts
// back to the page, and yield after a slow seed so other workers can continue.
const words=new Uint32Array(256);
function runBatch(m,d) {
  key='';
  const results=[], batch=[], explicit=d.seeds||(d.seed!=null?[d.seed]:null);
  let checked=0,centerRejected=0,hutsPassedOnly=0;
  const limit=explicit?explicit.length:words.length/2;
  if(!explicit)crypto.getRandomValues(words);
  const until=performance.now()+75;
  for(let i=0;i<limit;i++){
    let lo,hi;
    if(explicit){
      const bits=BigInt.asUintN(64,BigInt(explicit[i]));
      lo=Number(bits&4294967295n);hi=Number(bits>>32n);
    }else{
      lo=words[i*2];hi=words[i*2+1];
    }
    const r=d.season7?searchSeed(m,lo,hi):searchOne(m,d,lo,hi);
    checked++;
    if(d.season7){
      if(r?.rejected){centerRejected++;if(r.huts>=4)hutsPassedOnly++;}
      else if(r){
        r.seed=seedText(lo,hi);results.push(r);
        if(r.match)break;
      }
    }else if(explicit||(!r.rejected&&r.found===r.total)){
      batch.push({...r,seed:seedText(lo,hi)});
      if(!d.continuous&&!r.rejected&&r.found===r.total)break;
    }
    if(!explicit&&performance.now()>=until)break;
  }
  postMessage(d.season7?{checked,results,centerRejected,hutsPassedOnly}:{checked,batch});
}
function seedText(lo,hi) {
  return BigInt.asIntN(64,(BigInt(hi)<<32n)|BigInt(lo)).toString();
}
const rejected={search:true,rejected:true,total:0,found:0};
function searchOne(m,d,lo,hi) {
  // Run the single-point check before scanning any areas or structures.
  if(d.mushroom){
    if(m._biome_score(lo,hi,d.radius,0,d.mushroom,0)<0)return rejected;
  }else if(d.filters?.length||d.structuresRequired?.length)m._init(0,lo,hi);
  for(const f of d.filters||[]){
    if(f.scope!=='border'&&!m._near_biome(f.biome,f.distance,d.radius))return rejected;
  }
  for(const f of d.structuresRequired||[]){
    const whole=f.scope==='border',r=whole?d.radius:Math.min(f.distance,d.radius);
    const p=m._structure_points(f.type,-r,-r,whole?r:r+1,whole?r:r+1)>>2;
    let count=0;
    for(let i=0;i<m.HEAP32[p];i++){
      const x=m.HEAP32[p+1+i*2],z=m.HEAP32[p+2+i*2];
      if(x>=-d.radius&&z>=-d.radius&&x<d.radius&&z<d.radius&&(whole||x*x+z*z<=r*r)){
        if(++count>=(f.quantity||1))break;
      }
    }
    if(count<(f.quantity||1))return rejected;
  }
  for(const f of d.filters||[]){
    if(f.scope==='border'&&!m._near_biome(f.biome,-1,d.radius))return rejected;
  }
  const raw=d.all?m._biome_score(lo,hi,d.radius,+d.underground,0,1):257;
  return raw<0?rejected:{search:true,rejected:false,total:raw>>8,found:raw&255};
}

const R=3000, MUSHROOM=14, PLAINS=1, DAPPLED=188, HUT=3;
const oceans=new Uint8Array(256);
for(const id of [0,10,24,44,45,46,48,49,50])oceans[id]=1;
let surface=new Uint8Array(),visited=new Uint8Array(),work=new Int32Array();

function readSurface(m,step) {
  const start=Math.ceil(-R/step), end=Math.ceil(R/step), n=end-start;
  if(surface.length<n*n)surface=new Uint8Array(n*n);
  const data=surface.subarray(0,n*n);
  for(let z=start;z<end;z+=256) for(let x=start;x<end;x+=256) {
    const w=Math.min(256,end-x), h=Math.min(256,end-z);
    const ptr=m._tile(x,z,step,63,w,h,0);
    if(!ptr) throw Error('Biome tile generation failed');
    const view=m.HEAPU8.subarray(ptr+4*w*h,ptr+5*w*h);
    for(let j=0;j<h;j++) data.set(view.subarray(j*w,(j+1)*w),(z-start+j)*n+x-start);
  }
  return {data,n};
}

// Count enclosed landmasses containing Mushroom Fields once each.
// Rivers connect land. Islands cut off by the border do not count.
function analyzeSurface({data,n}) {
  const len=data.length;
  if(visited.length<len){visited=new Uint8Array(len);work=new Int32Array(len);}
  const seen=visited,queue=work;
  seen.fill(0,0,len);
  let dappled=0,islands=0;
  for(let i=0;i<len;i++){
    if(data[i]===DAPPLED)dappled++;
    if(data[i]!==MUSHROOM||seen[i])continue;
    let head=0,tail=0,touchesEdge=false;
    const visit=q=>{
      if(!seen[q]&&!oceans[data[q]]){seen[q]=1;queue[tail++]=q;}
    };
    visit(i);
    while(head<tail){
      const p=queue[head++],x=p%n,z=Math.floor(p/n);
      if(x===0||x===n-1||z===0||z===n-1)touchesEdge=true;
      if(x>0)visit(p-1);if(x<n-1)visit(p+1);
      if(z>0)visit(p-n);if(z<n-1)visit(p+n);
    }
    if(!touchesEdge)islands++;
  }
  return {dappled:100*dappled/len,islands};
}
function pass(r){
  return [r.center,r.dappled>=0.8,r.islands>=2,r.huts>=4,r.total>0&&r.found===r.total];
}
function score(r){
  return 20*(Number(r.center)+Math.min(1,r.dappled/0.8)+Math.min(1,r.islands/2)+
             Math.min(1,r.huts/4)+r.found/r.total);
}
function searchSeed(m,lo,hi){
  // A one-block tile with cave replacement disabled gives the exact biome at Y=63.
  m._init(0,lo,hi);
  const origin=m._tile(0,0,1,63,1,1,1);
  if(!origin)throw Error('Origin check failed');
  if(m.HEAPU8[origin+4]!==PLAINS)return null;
  const p=m._structure_points(HUT,-R,-R,R,R)>>2;
  const huts=m.HEAP32[p];
  if(huts<4)return {rejected:true,huts};
  const raw=m._biome_score(lo,hi,R,1,0,1);
  if(raw<0)throw Error('Biome score failed');
  if(!(raw>>8)||(raw&255)!==(raw>>8))return {rejected:true,huts};
  const coarse=analyzeSurface(readSurface(m,16));
  let r={center:true,huts,...coarse,found:raw&255,total:raw>>8,dense:false};
  // Allow margin for shoreline and forest boundaries on the coarse grid.
  if(coarse.islands>=1 && coarse.dappled>=0.65){
    r={...r,...analyzeSurface(readSurface(m,4)),dense:true};
    if(pass(r).every(Boolean)){
      const v=m._verify_biomes(R,1);
      r.found=v&255;r.total=v>>8;r.biomesDense=true;
      if(r.total<=0||r.found!==r.total)return {rejected:true,huts};
    }
  }
  r.passes=pass(r);r.score=score(r);
  r.match=Boolean(r.dense&&r.biomesDense&&r.passes.every(Boolean));
  return r;
}
