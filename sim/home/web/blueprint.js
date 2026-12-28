'use strict';
// A read-only view. Sample state and probe anchors never go through commit().
const houseView=(()=>{
 const samples=[['','当前家园'],['10','二房'],['30','三房'],['50','四房'],['100','五房'],['540','252 步重排'],['820','阁楼复摆'],['930','五步腾位'],['stack','卡位演示']];
 const colors=['#ed936c','#71c2ae','#b7a0f0','#f7c064','#85bfdf','#f298ab','#b4cd73','#d6a780'];
 const why={outside:'超出边界',reserved:'屋顶禁放',occupied:'已有占用',support:'缺少支撑',clearance:'预留格越界',waste_overlap:'排泄物重叠',waste_boundary:'排泄物越界',waste_support:'排泄物缺少支撑'};
 const modes={greedy:'自动试排',check:'指定坐标',archive:'归档坐标',archive_restored:'归档恢复',archive_unverified:'归档待核对',empty:'空房',partial:'部分试排'};
 const name=id=>(data.furniture[id]?.name||id).replaceAll('\u200b','');
 const panel=()=>'<div id="houseView"><div class="hint">正在读取全屋网格…</div></div>';
 const swatch=i=>colors[i%colors.length];
 const text=(x,y,t,size,fill='#fff4d9')=>`<text x="${x}" y="${y}" text-anchor="middle" dominant-baseline="central" font-size="${size}" font-weight="650" fill="${fill}">${esc(t)}</text>`;
 function roof(w,eave,top,bottom){
  const peak=top-.7,mid=w/2;
  let out=`<defs>
   <linearGradient id="bpNight" x2="0" y2="1"><stop stop-color="#282640"/><stop offset="1" stop-color="#625180"/></linearGradient>
   <pattern id="bpHatch" width=".31" height=".31" patternUnits="userSpaceOnUse" patternTransform="rotate(42)"><rect width=".31" height=".31" fill="#615778"/><path d="M0 0V.31" stroke="#867b98" stroke-width=".1"/></pattern>
   <pattern id="bpWood" width="2.8" height=".48" patternUnits="userSpaceOnUse"><rect width="2.8" height=".48" fill="#78514d"/><path d="M0 0H2.8V.48" fill="none" stroke="#543a43" stroke-width=".08"/></pattern>
  </defs>
  <rect x="-20" y="-10" width="${w+40}" height="${bottom+25}" fill="url(#bpNight)"/>`;
  for(let i=0;i<65;i++)out+=`<circle cx="${(i*7.821)%(w+4)-2}" cy="${(i*13.721)%(eave+1)-1}" r="${i%6 ? .035 : .065}" fill="#fff3cd" opacity=".68"/>`;
  out+=`<circle cx="${w*.89}" cy="${peak+1}" r="1.05" fill="#ffdfa3"/><circle cx="${w*.89+.39}" cy="${peak+.69}" r=".94" fill="#302d4b"/>
  <rect x="${w*.15}" y="${peak+1.45}" width="1.42" height="${eave-peak-1.45}" fill="url(#bpWood)" stroke="#37263b" stroke-width=".16"/>
  <rect x="${w*.15-.18}" y="${peak+1.15}" width="1.8" height=".55" rx=".06" fill="#c58670"/>
  <rect x=".34" y="${eave-.4}" width="${w-.68}" height="${bottom-eave+1.2}" rx=".15" fill="url(#bpWood)" stroke="#392c42" stroke-width=".18"/>
  <path d="M-1 ${eave} L${mid} ${peak} L${w+1} ${eave} Z" fill="#524763" stroke="#433250" stroke-width=".6" stroke-linejoin="round"/>
  <path d="M-1 ${eave} L${mid} ${peak} L${w+1} ${eave}" fill="none" stroke="#f5c190" stroke-width=".24" stroke-linejoin="round" stroke-linecap="round"/>
  <rect x="-.3" y="${bottom+.75}" width="${w+.6}" height=".29" fill="#cca982" rx=".14"/>`;
  return out;
 }
 function grid(k,z,x,y,focus,pick,probing,zoom){
  const active=k===focus, chosen=active?z.pieces[pick]:null;
  let out=`<g data-zone="${esc(k)}" transform="translate(${x} ${y})">`, marks='',labels='';
  if(k!=='Attic')out+=`<rect width="${z.w}" height="${z.h}" rx=".08" fill="#fff2d7" stroke="${active?'#ffd16c':'#453245'}" stroke-width=".24"/>`;
  const valid=new Set(z.probe?.valid.map(p=>p.join())||[]);
  const centers=new Map();
  for(let row=0;row<z.h;row++)for(let col=0;col<z.w;col++){
   const base=z.base[row][col],live=z.live[row][col],n=z.grid[row][col],i=n-1;
   const xy=[col+1,z.h-row],ok=valid.has(xy.join()),blocked=base!==0;
   if(base===6&&!zoom)continue;
   let fill=blocked?'url(#bpHatch)':(col+row)%2?'#fbefd9':'#fff5e4';
   if(i>=0)fill=swatch(i);
   if(live===5)fill='#a77856';
   const selected=i>=0&&active&&i===pick;
   if(i>=0&&!centers.has(i))centers.set(i,[col+.5,row+.5]);
   const edge=selected?'#39235d':chosen?.parents.includes(i)?'#056f6d':chosen?.children.includes(i)?'#cf552c':'';
   const opacity=base===6 ? .32 : probing&&i>=0 ? .57 : chosen&&i>=0&&!edge ? .71 : 1;
   out+=`<rect class="bp-cell" data-xy="${xy}" x="${col+.015}" y="${row+.015}" width=".97" height=".97" rx=".065" fill="${fill}" opacity="${opacity}" stroke="${edge||(blocked?'#776a85':i>=0?'#4e354955':'#caa88188')}" stroke-width="${edge ? .105 : .035}"/>`;
   if(live===2)marks+=`<path d="M${col+.08} ${row+.095}h.84" stroke="#126664" stroke-width=".15"/>`;
   if(ok)marks+=`<circle cx="${col+.5}" cy="${row+.5}" r=".29" fill="#078463" stroke="white" stroke-width=".07"/><path d="M${col+.34} ${row+.5}h.32m-.16 -.16v.32" stroke="white" stroke-width=".065"/>`;
  }
  for(const [i,[cx,cy]] of centers)labels+=text(cx,cy,i+1,.56,'#352d41');
  if(chosen?.at){
   const [ax,ay]=chosen.at;
   for(const [dx,dy,t] of chosen.body)if(t===4)marks+=`<rect x="${ax+dx-.94}" y="${z.h-ay-dy+.06}" width=".88" height=".88" stroke="#724eb2" stroke-width=".09" stroke-dasharray=".16 .09" fill="none"/>`;
   for(const [dx,dy] of chosen.feet)marks+=`<circle cx="${ax+dx-.5}" cy="${z.h-ay-dy+.5}" r=".17" fill="#1d6759" stroke="white" stroke-width=".055"/>`;
  }
  if(chosen?.original&&String(chosen.at)!==String(chosen.original)){
   const [a,b]=chosen.original;
   for(const [dx,dy,t] of chosen.body)if(t!==4)marks+=`<rect x="${a+dx-.95}" y="${z.h-b-dy+.05}" width=".9" height=".9" fill="#ff635b" fill-opacity=".12" stroke="#b32139" stroke-width=".1" stroke-dasharray=".17 .07"/>`;
  }
  for(const cat of z.cats)if(cat.cell)marks+=`<circle cx="${cat.cell[0]-.2}" cy="${z.h-cat.cell[1]+.77}" r=".14" fill="#733ed1" stroke="white" stroke-width=".05"/>`;
  const title=roomLabel(k)+'  ·  '+z.w+' × '+z.h;
  return out+`<g pointer-events="none">${marks}${labels}</g><rect data-choose="1" x="${z.w/2-4.25}" y="${z.h+.07}" width="8.5" height=".86" rx=".28" fill="${active?'#ffdc92':'#45354b'}"/>`+text(z.w/2,z.h+.5,title,.58,active?'#433148':'#ffe7ca')+'</g>';
 }
 function scene(d,focus,pick,zoom,probe){
  const pairs=Object.entries(d.rooms),w=d.house==='House1'?18:35;
  const attic=d.rooms.Attic,roofH=attic?.h||(w===18?5:9);
  const eave=roofH+2,top=(attic?.origin?.[1]??(d.house==='House3'?17:9))+eave;
  let min=1;
  for(const [,z] of pairs)if(z.origin)min=Math.min(min,z.origin[1]);
  const bottom=top-min;
  // Nonstandard imported rooms can have no placement in this house model.
  let extra=bottom+2;
  for(const [,z] of pairs){
   if(z.origin)z.screen=[z.origin[0],top-z.origin[1]-z.h];
   else {z.screen=[0,extra];extra+=z.h+2}
  }
  const z=d.rooms[focus], [fx,fy]=z.screen;
  const vw=Math.max(w,...pairs.map(([,v])=>v.w));
  const vb=zoom?[fx-1.2,fy-1.2,z.w+2.4,z.h+2.55]:[-1.9,0,vw+3.8,extra];
  const layers=pairs.filter(([k])=>!zoom||k===focus).map(([k,v])=>grid(k,v,...v.screen,focus,pick,!!probe,zoom)).join('');
  const axes=zoom?Array.from({length:z.w},(_,i)=>text(fx+i+.5,fy-.55,i+1,.41)).join('')+
   Array.from({length:z.h},(_,i)=>text(fx-.56,fy+z.h-i-.5,i+1,.41)).join(''):'';
  const backdrop=zoom?`<rect x="${fx-2}" y="${fy-2}" width="${z.w+4}" height="${z.h+4}" fill="#352e4b"/>`:'';
  return `<svg id="bpScene"  viewBox="${vb.join(' ')}" role="img" aria-label="家园剖面与家具格" style="min-width:${zoom?vb[2]*16:0}px">${roof(w,eave,2,bottom)}${backdrop}${axes}${layers}<g id="bpGhost" pointer-events="none"></g></svg>`;
 }
 const tags=(items,key)=>items.map(i=>`<button class="bp-jump" data-pick="${i}" title="${esc(name(key.pieces[i].id))}">#${i+1}</button>`).join(' ')||'无';
 function detail(z,pick){
  const v=z.pieces[pick];
  if(!v)return '<div class="bp-note">点选格子或下方清单，查看家具编号、占地与支撑关系。</div>';
  const f=data.furniture[v.id];
  const blocking=new Set();
  if(v.original&&String(v.original)!==String(v.at)){
   for(const [dx,dy,t] of v.body){
    if(t===4)continue;
    const owner=z.grid[z.h-v.original[1]-dy]?.[v.original[0]+dx-1];
    if(owner>0&&owner!==pick+1)blocking.add(owner-1);
   }
  }
  const effects=Object.entries(f.effects).map(([k,n])=>esc(fields[k]||k)+' '+(n>0?'+':'')+fmt(n*(v.rare?2:1))).join('　');
  return `<div class="bp-detail"><div><b>#${pick+1}　${esc(name(v.id))}</b>${v.special?' <small>特殊</small>':''}${v.rare?' <small>稀有</small>':''}</div>
   <small>${v.at?'左下 ['+v.at.join(', ')+']':'未排入'}　·　占 ${v.body.filter(p=>p[2]!==4).length} 格　·　${v.feet.length} 个支撑点</small>
   ${v.original&&String(v.original)!==String(v.at)?`<small class="bp-red">红色虚线为原位 [${v.original.join(', ')}]</small>`:''}
   ${blocking.size?`<div>原位现由 ${tags([...blocking],z)} 占用</div>`:''}
   <div class="bp-effects">${effects||'无数值效果'}</div><div>下方支撑　${v.parents.length?tags(v.parents,z):v.feet.length&&v.at?'房屋结构':'无'}</div>
   <div>依赖它的家具　${tags(v.children,z)}</div>
   <button class="mini" data-try="${esc(v.id)}">${v.at?'试放一件同款':'检查可用落点'}</button></div>`;
 }
 function inspectRoom(d,k,pick){
  const z=d.rooms[k], used=z.capacity-z.free;
  const issues=z.issues.map(q=>'#'+(q.index+1)+' ['+q.cell.join()+'] '+(why[q.code]||q.code));
  const list=z.pieces.map((v,i)=>`<button data-pick="${i}" class="${i===pick?'on':''}"><i style="background:${swatch(i)}">${i+1}</i><span>${esc(name(v.id))}</span><small>${v.at?'['+v.at.join(', ')+']':'未排入'}</small></button>`).join('');
  return `<div class="bp-room"><div class="split"><h2>${esc(roomLabel(k))}</h2><span class="chip">${z.w} × ${z.h}</span></div>
   <small>${z.origin?'房间原点 ['+z.origin.join(', ')+']':'房型外单独显示'}　·　${({search:'pureF 搜索补齐',protected:'保护原位',fallback:'回退原位'})[z.method]||modes[z.mode]||esc(z.mode)}</small>
   <div class="bp-counts"><div><strong>${z.pieces.length}</strong>家具</div><div><strong>${z.free}</strong>空格</div><div><strong>${z.capacity}</strong>可用格</div></div>
   <div class="bp-track"><i style="width:${100*used/z.capacity}%"></i></div><div class="split"><small>已占 ${used} 格</small><small>结构禁放 ${z.w*z.h-z.capacity} 格</small></div>
   ${z.probe?`<div class="bp-note ${z.probe.valid.length?'ok':'bad'}">${esc(name(z.probe.item))} · <b>${z.probe.valid.length} 个合法落点</b><br>绿色标记为可放位置的左下角，逐个独立计算。</div>`:''}
   ${z.unplaced.length?`<div class="bp-note bad">未通过试排 ${tags(z.unplaced,z)}</div>`:''}
   ${issues.length?'<div class="bp-note bad">'+issues.map(esc).join('<br>')+'</div>':''}
   ${detail(z,pick)}
   <div class="bp-list">${list||'<small>这间房还没有家具</small>'}</div>
   </div>`;
 }
 async function start(){
  const root=$('#houseView');
  let d,optimized=false,reflow=false,focus=room,pick=-1,zoom=false,probe='',step=0,example='',query='',request=0,delay;
  const catalog=Object.entries(data.furniture).filter(([,v])=>v.model&&!v.removed).map(([k])=>[k,name(k)]);
  const choices=()=>opts(catalog.filter(([id,label])=>id===probe||(label+id).toLowerCase().includes(query.toLowerCase())),probe);
  async function load(){
   const id=++request;
   root.setAttribute('aria-busy','true');
   try{
    const next=await api('blueprint',{state:s,example,step,probe,reflow,optimized});
    if(id!==request||!root.isConnected)return;
    d=next;
    if(!d.rooms[focus])focus=Object.keys(d.rooms)[0];
    paint();
   }catch(e){
    if(id!==request)return;
    if(!d)root.innerHTML='<div class="bp-note bad">'+esc(e.message)+'</div>';
    toast(e.message);
   }
   finally{if(id===request)root.removeAttribute('aria-busy')}
  }
  function paint(){
   const all=Object.entries(d.rooms);
   const previousScroll=root.querySelector('.bp-canvas')?.scrollLeft||0;
   const missing=all.reduce((n,[,z])=>n+z.unplaced.length,0);
   const sum=key=>all.reduce((n,[,z])=>n+z[key],0);
   const a=d.last;
   const methodCount=key=>all.filter(([,z])=>z.method===key).length;
   const note=optimized?'pureF · 搜索补齐 '+methodCount('search')+' 间，回退原位 '+methodCount('fallback')+' 间，保护跳过 '+methodCount('protected')+' 间。全屋 '+missing+' 件未排入。':'模拟器逐房试排 · 全屋 '+missing+' 件未排入。忽略原坐标，包含特殊家具，不写入家园。';
   const label=a?(a.op==='store'?'收起':'放下')+' · '+roomLabel(a.room)+' · '+name(a.item):'调配前';
   const replay=d.total&&example!=='820'?`<div class="bp-replay">
    <button data-step="0">起点</button><button data-step="${step-1}" aria-label="上一步" ${step?'':'disabled'}>‹</button>
    <input id="bpRange" type="range" aria-label="回放进度" min="0" max="${d.total}" value="${step}">
    <button data-step="${step+1}" aria-label="下一步" ${step===d.total?'disabled':''}>›</button><button data-step="${d.total}">终点</button>
    <b id="bpIndex">${step} / ${d.total}</b><span>${esc(label)}</span></div>`:'';
   const lead=example==='930'?'开局 4 / 种子 8 · 第 930 晚 · 移开两幅画，插入边桌，再放回画。':example==='stack'?'卡位演示 · 试放最后一块小石头，观察哪一步腾出了支撑点。':example?'pureF · C 组开局 2 / 种子 5 · 第 '+example+' 晚 · 仅回放家具':'当前模拟场景 · 只读预览';
   const drawing=scene(d,focus,pick,zoom,probe);
   const roomButtons=all.sort((a,b)=>a[1].screen[1]-b[1].screen[1]||a[1].screen[0]-b[1].screen[0]).map(([k,z])=>`<button data-focus="${esc(k)}" class="${focus===k?'on':''}">${esc(roomLabel(k))}${z.unplaced.length?' (缺'+z.unplaced.length+')':''}${z.probe?' · '+z.probe.valid.length:''}</button>`).join('');
   $('#date').textContent=example?(example==='stack'?'演示':'样本 D'+example):'D'+s.day;
   $('#date').title=lead;
   root.innerHTML=`<div class="bp-toolbar"><div class="bp-tabs">${samples.map(([id,t])=>`<button data-example="${id}" class="${example===id?'on':''}">${t}</button>`).join('')}</div>
   <small>${lead}</small></div>${replay}
   <div class="bp-main"><section class="bp-map">
    <div class="bp-summary"><div><strong>${all.length} 间房</strong><span>${sum('capacity')-sum('free')} / ${sum('capacity')} 格已占用</span></div>
    <div><button id="bpCompare" aria-pressed="${reflow&&!optimized}">${reflow&&!optimized?'返回原位':'重新试排'}</button><button id="bpPure" aria-pressed="${optimized}">${optimized?'返回原位':'pureF 优化'}</button><button id="bpZoom">${zoom?'返回全屋':'放大选中房间'}</button></div></div>
    ${reflow?`<div class="bp-warning">${note}</div>`:''}
    <div class="bp-canvas">${drawing}</div>
    <div id="bpHint" role="status">点选房间内的格子，查看坐标和占用情况</div>
    <div class="bp-legend"><span><i></i>空格</span><span><i></i>禁放</span><span><i></i>可承重面</span><span><i></i>支撑点</span><span><i></i>猫咪位置</span><span>数字为房内家具编号</span></div>
    <div class="bp-probe"><strong>试放</strong><input id="bpQuery" aria-label="搜索试放家具" placeholder="搜索家具名或 ID" value="${esc(query)}">
    <select id="bpItem" aria-label="试放家具"><option value="">选择一件家具</option>${choices()}</select>
    <button id="bpClear" ${probe||query?'':'disabled'}>清除</button></div>
    <div class="bp-note">试放只检查新家具的占地和支撑，不消耗库存。坐标从各房左下角 [1, 1] 起算。紫色虚线表示预留区，选中家具后可查看支撑点。</div>
   </section><section class="bp-inspect"><div class="bp-tabs">${roomButtons}</div>${inspectRoom(d,focus,pick)}</section></div>`;
   root.querySelector('.bp-canvas').scrollLeft=previousScroll;
   const selected=root.querySelector('.bp-list .on');
   if(selected){
    const list=selected.parentElement;
    list.scrollTop=selected.offsetTop-list.offsetTop-list.clientHeight/2;
   }
  }
  function hover(cell){
   const key=cell.closest('[data-zone]').dataset.zone,z=d.rooms[key];
   const [x,y]=cell.dataset.xy.split(',').map(Number),r=z.h-y,i=z.grid[r][x-1]-1;
   const p=z.probe,ghost=$('#bpGhost');
   const parts=[roomLabel(key),'['+x+', '+y+']',z.live[r][x-1]===5?'排泄物':i>=0?'#'+(i+1)+' '+name(z.pieces[i].id):z.base[r][x-1]?'结构禁放':'空格'];
   if(z.live[r][x-1]===2)parts.push('可承重');
   for(const cat of z.cats)if(cat.cell?.join()===cell.dataset.xy)parts.push(cat.name);
   ghost.innerHTML='';
   if(p){
    const faults=p.failed[cell.dataset.xy];
    parts.push(faults?faults.map(k=>why[k]).join('、'):'可放置');
    const col=faults?'#cd3e54':'#058664';
    const [left,top]=z.screen;
    ghost.innerHTML=p.body.map(([dx,dy,t])=>`<rect x="${left+x-1+dx+.06}" y="${top+r-dy+.06}" width=".88" height=".88" rx=".1" stroke="${col}" stroke-width=".12" fill="${col}" fill-opacity=".2" ${t===4?'stroke-dasharray=".16 .08"':''}/>`).join('')+
      p.feet.map(([dx,dy])=>`<circle cx="${left+x+dx-.5}" cy="${top+r-dy+.5}" r=".16" fill="${col}"/>`).join('');
   }
   $('#bpHint').textContent=parts.join('　·　');
  }
  root.onpointermove=e=>{
   if(e.target.dataset.xy)hover(e.target);
   else if($('#bpGhost')?.firstChild)$('#bpGhost').replaceChildren();
  };
  root.onclick=e=>{
   const b=e.target.closest('button,[data-zone]');
   if(!b||root.hasAttribute('aria-busy'))return;
   const t=b.dataset;
   clearTimeout(delay);
   if(t.example!==undefined){
    example=t.example; step=0; zoom=false; pick=-1; focus=example?'Floor1_Large':room;
    optimized=false;reflow=example==='820';
    if(reflow||example==='930')focus='Attic';
    probe=example==='930'?'set_angelic_sidetable':example==='stack'?'object_smallrock':'';query='';return load();
   }
   if(b.id==='bpCompare'){reflow=optimized||!reflow;optimized=false;return load()}
   if(b.id==='bpPure'){optimized=!optimized;reflow=optimized;return load()}
   if(t.step!==undefined){step=+t.step;optimized=false;reflow=false;pick=-1;return load()}
   if(t.try||b.id==='bpClear'){probe=t.try||'';query='';return load()}
   if(t.focus||t.zone){
    focus=t.focus||t.zone;pick=-1;
    const xy=e.target.dataset.xy;
    if(xy){
     const [x,y]=xy.split(',').map(Number),z=d.rooms[focus];
     pick=Math.max(-1,z.grid[z.h-y][x-1]-1);
    }
    paint();
    if(xy){
     const cell=root.querySelector('[data-zone="'+focus+'"] [data-xy="'+xy+'"]');
     if(cell)hover(cell);
    }
    return;
   }
   if(t.pick!==undefined)pick=+t.pick;
   if(b.id==='bpZoom')zoom=!zoom;
   paint();
  };
  root.oninput=e=>{
   if(e.target.id==='bpQuery'){
    query=e.target.value;$('#bpClear').disabled=false;
    $('#bpItem').innerHTML='<option value="">选择一件家具</option>'+choices();
   }
   if(e.target.id==='bpRange'){
    const n=+e.target.value;
    $('#bpIndex').textContent=n+' / '+d.total;
    clearTimeout(delay);
    delay=setTimeout(()=>{step=n;pick=-1;optimized=false;reflow=false;load()},180);
   }
  };
  root.onchange=e=>{
   if(e.target.id==='bpItem'){probe=e.target.value;load()}
   if(e.target.id==='bpRange'){clearTimeout(delay);step=+e.target.value;optimized=false;reflow=false;pick=-1;load()}
  };
  await load();
 }
 return {panel,start};
})();
