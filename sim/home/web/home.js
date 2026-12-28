'use strict';
const $=s=>document.querySelector(s), page=$('#page'), modal=$('#modal');
const esc=x=>String(x??'').replace(/[&<>"']/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;',"'":'&#39;'}[c]));
const fmt=x=>Number(x.toFixed(3)),pct=x=>(x*100).toFixed(1)+'%', pretty=x=>JSON.stringify(x,null,2);
const tabs={overview:'家园总览',blueprint:'家园布局',rooms:'房间与家具',shops:'家园商店',quests:'NPC 任务',cats:'猫咪档案',visitors:'次晨来猫',history:'过夜记录',batch:'批量实验',settings:'模拟设置'};
const rooms={Floor1_Large:'一楼大房',Floor1_Small:'一楼小房',Attic:'阁楼',Floor2_Large:'二楼大房',Floor2_Small:'二楼小房'};
const fields={Guarantees:'保证主动继承',NoDefectRoll:'跳过附加疾病',Comfort:'舒适',Stimulation:'刺激',Appeal:'吸引',Health:'健康',Evolution:'进化',FoodStorage:'储粮',BreedSuppression:'禁配',PreventKittens:'禁生',RemoveKittenLimit:'名额豁免',PreventIncest:'防近交',PreventPoop:'防排便',FightRisk:'战斗风险',FightBonusRewards:'战斗奖励',AllowGayKittens:'同性生育',ExtraStrayChance:'额外来猫',PreventMovement:'阻止移动',FastHouseBossCountdown:'首领加速',StrayDisorderChance:'来猫疾病',HouseWeatherChance:'天气重试',RemoveCatsEachDay:'每日移除',Bulldozer:'推土机'};
const roomLabel=k=>rooms[k]||k.replace('Basement','地下室 ');
const paths={blueprint:'M2 11 12 3l10 8M4 10v11h16V10M4 14h16M12 14v7M9 10h6',visitors:'M14 3H4v18h10M10 12h12m-4-4 4 4-4 4',quests:'M9 5H5v16h14V5h-4M9 3h6v4H9zM8 13l3 3 5-6',shops:'M3 10l2-6h14l2 6a3 3 0 0 1-6 0 3 3 0 0 1-6 0 3 3 0 0 1-6 0zM5 13v7h14v-7M10 20v-5h4v5',checks:'M4 4h16v16H4zM8 12l3 3 6-7',overview:'M3 11L12 3l9 8v10h-6v-7H9v7H3z',rooms:'M3 4h18v16H3zM12 4v16M12 12h9',cats:'M4 10L5 3l5 4h4l5-4 1 7q4 11-8 11T4 10ZM8 13v1m8-1v1m-5 2h2',history:'M3 12a9 9 0 1 1 3 7M3 5v7h6m3-5v6l4 2',batch:'M4 20V9h4v11zm6 0V3h4v17zm6 0v-7h4v7z',settings:'M3 7h4m4 0h10M3 17h10m4 0h4M7 4h4v6H7zm6 10h4v6h-4z',moon:'M20 15a9 9 0 0 1-11-12A9.5 9.5 0 1 0 20 15Z',food:'M3 11h18q-1 10-9 10T3 11ZM5 10q0-5 5-4 3-6 6 0 4 0 3 4',heart:'M12 21L3 12C-2 4 8 1 12 7c4-6 14-3 9 5Z',star:'M12 2l3 7 7 3-7 3-3 7-3-7-7-3 7-3z'};
const icon=(name,size=20)=>'<svg aria-hidden="true" width="'+size+'" height="'+size+'" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.75" stroke-linecap="round" stroke-linejoin="round"><path d="'+paths[name]+'"/></svg>';
function avatar(i){
 const [color,patch,bg]=[['#8c819b','#635873','#eeeaf6'],['#f2b270','#c27b44','#fff0dc'],['#acadaf','#787889','#ecf0ec'],['#f5d7ba','#c99470','#f8ecdf'],['#b0a0c4','#7a6398','#f4eefc'],['#e4ae8f','#a26e59','#fbefe8'],['#96b7b0','#588884','#e3f2ee'],['#e4937e','#b55750','#ffebe5']][i%8];
 return '<svg class="portrait" viewBox="0 0 60 60"><circle cx="30" cy="30" r="30" fill="'+bg+'"/><path fill="'+color+'" d="M10 30L11 10Q12 8 23 17Q30 15 37 17Q48 8 49 10L50 30Q55 51 30 51T10 30"/><path fill="'+patch+'" d="M14 23L14 14L21 19ZM46 23L46 14L39 19Z'+(i%2?'M21 17l4 8 2-9m1 0 3 10 3-10':'M29 16q-4 16-19 17l1-8 10-7')+'"/><path fill="#fff5e6" d="M16 41Q26 40 30 28Q34 40 44 41Q43 50 30 50T16 41"/><path stroke="#392e40" fill="none" stroke-linecap="round" stroke-width="2.5" d="M21 30v3m18-3v3"/><path stroke="#392e40" fill="none" stroke-width="1.4" d="M25 39q3 3 5-1 2 4 5 1"/><path fill="#a66263" d="M27 35h6l-3 3z"/><path stroke="#65536a" d="M15 36L5 34m10 5L4 40m41-4 10-2m-10 5 11 1"/></svg>';
}
const sky='<svg class="sky" aria-hidden="true" viewBox="0 0 560 200" preserveAspectRatio="xMaxYMax slice"><defs><linearGradient id="hill"><stop stop-color="#51477c" stop-opacity="0"/><stop offset="1" stop-color="#ad92c8"/></linearGradient></defs><circle fill="#fff0c5" opacity=".1" cx="402" cy="71" r="84"/><circle fill="#ffe3a7" cx="402" cy="79" r="46"/><path fill="url(#hill)" d="M0 160Q170 25 290 120T560 70V200H0"/><g fill="#fff0c5">'+[[113,62],[239,33],[291,92],[500,48],[175,112],[535,112],[330,26]].map(([x,y],i)=>'<path transform="translate('+x+' '+y+') scale('+(i%2?1:.6)+')" d="M0-7L2-1 7 0 1 2 0 7-2 1-7 0-1-2Z"/>').join('')+'</g><g fill="#3c345f"><path d="M121 200l132-74 97 48 50-33 95 44 65-33v48"/><path d="M203 165V115h17v49M470 191v-62l48-39 42 33v77"/><path d="M450 142l68-61 49 40v12l-49-40-58 54"/></g><path fill="#ffd796" d="M506 132h10v13h-10zm14 0h10v13h-10zm-14 17h10v13h-10zm14 0h10v13h-10zM253 154h12v18h-12z"/><g fill="#282440"><path d="M162 200q109-37 190-19t208-8v27"/><path d="M328 191q-17-21 4-53l-8-15 1-24 15 11 21-2 14-13-1 28q-2 12-13 15 19 30 7 52Z"/><path fill="none" stroke="#282440" stroke-width="10" stroke-linecap="round" d="M337 181q-40 19-40-7t-17-14"/><path d="M393 190q-9-22 5-37-8-5-8-15v-16l12 9h14l11-10v21q0 8-9 13 17 20 4 36Z"/><path stroke="#282440" stroke-width="7" stroke-linecap="round" fill="none" d="M415 182q33 12 33-9t11-8"/></g></svg>';
let s,data,ins,info,tab='overview',room='Floor1_Large',duo=[],history=[],sel=0,results=null,notes={},busy=false,lastN=1;
const opts=(entries,current)=>entries.map(([v,t])=>'<option value="'+esc(v)+'" '+(String(v)===String(current)?'selected':'')+'>'+esc(t)+'</option>').join('');
const roomOptions=val=>opts(Object.keys(s.rooms).map(k=>[k,roomLabel(k)]),val);
const numOpts=(ns,val)=>opts(ns.map(n=>[n,n+' 晚']),val);
const residents=()=>s.cats.filter(c=>!c.away);
const byId=i=>s.cats.find(c=>c.id===Number(i));
function toast(msg){const el=$('#toast');el.textContent=msg;el.hidden=false;clearTimeout(toast.t);toast.t=setTimeout(()=>el.hidden=true,4500)}
async function api(op,body){
 const response=await fetch('/api/v1/'+op,body?{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(body)}:{});
 const d=await response.json();if(!response.ok)throw Error(d.error||'请求失败');return d;
}
async function lock(fn){if(busy)return;busy=true;try{await fn()}catch(e){if(modal.open){let err=modal.querySelector('.notice');if(!err){err=document.createElement('div');err.className='notice';modal.prepend(err)}err.textContent=e.message}else toast(e.message)}finally{busy=false}}
const metric=(name,label,value,unit,c,f)=>'<div class="metric"><div class="icon" style="--c:'+c+';--f:'+f+'">'+icon(name,23)+'</div><div><small class="label">'+label+'</small><strong>'+esc(value)+'</strong><small>'+unit+'</small></div></div>';
const hero=()=>'<section class="hero">'+sky+'<div class="hero-text"><div class="kicker">'+(s.source?'归档':'实验')+' · '+esc(s.house)+'　/　'+Object.keys(s.rooms).length+' 间房　·　'+(s.progress?'完成度 '+s.progress.percent+'%　·　':'')+ins.date.month+' 月 '+ins.date.day+' 日　·　'+(s.weather==='None'?'晴夜':esc(s.weather))+'</div><h2>第 '+s.day+' 天的家园</h2><div class="actions"><select aria-label="推演时长" id="duration">'+numOpts([1,3,7,14,30],lastN)+'</select><button data-act="run">'+icon('moon',18)+'开始推演</button></div></div></section>';
function metrics(){
 const cats=residents(),adult=ins.cats.filter(c=>!c.young&&cats.some(x=>x.id===c.id)).length;
 return '<div class="metrics">'+metric('cats','在家猫咪',cats.length,'只','#ede8fb','#7563ad')+metric('heart','成年猫咪',adult,'只','#fce9e2','#ab665a')+metric('food','剩余口粮',s.food,'份','#fbefd9','#a67539')+metric('star','全 7 个体',cats.filter(c=>Math.min(...c.stats)===7).length,'只','#e1f2ed','#427d70')+'</div>';
}
function roomTabs(){
 return '<div class="tabs">'+Object.keys(s.rooms).map(k=>'<button data-room="'+esc(k)+'" class="'+(room===k?'active':'')+'">'+esc(roomLabel(k))+' · '+residents().filter(c=>c.room===k).length+'</button>').join('')+'</div>';
}
const injuryNames=['前爪受伤','肌腱撕裂','肋骨受伤','脑震荡','面部受伤','腿部受伤','厄运','烧伤','出血','中毒','诅咒','辐射'];
const injuryText=c=>c.injuries.map((n,i)=>n?(injuryNames[i]||'伤病槽 '+i)+' × '+n:'').filter(Boolean).join('、')||'无';
const labels=['力','敏','体','智','速','魅','运'];
const gearNames={head:'头部',face:'面部',neck:'颈部',weapon:'武器',trinket:'饰品'};
function gearText(item){
 const v=data.equipment[item.name];
 const change=v?.stats.map((n,i)=>n?labels[i]+(n>0?'+':'')+n:'').filter(Boolean).join(' ');
 return [gearNames[v?.kind],item.name,item.status?'状态 '+item.status:'',item.durability>=0?'耐久 '+item.durability:'',change].filter(Boolean).join(' · ');
}
function medical(c,h){
 const drugs=h.slots.map((v,i)=>'<span class="chip">疾病 '+(i+1)+' · '+esc(v||'空')+'</span>').join('');
 const locks=Object.entries(h.locked).map(([k,v])=>gearNames[k]+' · '+esc(v.join('、'))).join('　');
 const chances=[['尝试疗伤',h.heal_attempt],['清除一项疾病',h.cure],['尝试患病',h.illness_attempt],['实际新增',h.illness]];
 return '<div class="stack medical"><h3>疾病与治疗</h3><div class="row">'+drugs+'</div>'+
 (locks?'<p class="locked">锁定装备槽　'+locks+'</p>':'')+
 (c.away?'<p class="hint">离家期间不参加家园治疗。</p>':
 '<div class="health-grid">'+chances.map(([label,p])=>'<div><small>'+label+'</small><b>'+pct(p)+'</b></div>').join('')+'</div>'+
 '<p class="hint">按当前状态到达治疗阶段估算，已考虑疗伤、清病、患病的先后顺序。'+(h.full?'两槽已满，卫生恶化仍会抽取疾病，不会替换现有疾病。':'重名时最多重抽 25 次。')+'</p>')+'</div>';
}
function gearDelta(v){
 return v.map((n,i)=>n?labels[i]+(n>0?'+':'')+n:'').filter(Boolean).join('　')||'七维不变';
}
function loadoutPanel(g){
 const armor=g.per_empty.some(Boolean);
 if(!armor&&!Object.keys(g.items).length)return '';
 const sets=Object.entries(g.sets).map(([key,v])=>'<div class="gear-line"><span>'+esc(key)+'　'+v.pieces+(v.credit?' + '+v.credit:'')+' / '+v.required+'</span><span>'+(v.active?'已激活'+(v.delta.some(Boolean)?' · '+gearDelta(v.delta):''):'未激活')+'</span></div>').join('');
 const delta=armor?'<p class="hint">空护甲位 '+g.empty.length+' 个 · 每个 '+gearDelta(g.per_empty)+'</p>':'';
 const guard=[g.immune?'免疫受伤':'',g.force.length?'指定受伤 '+g.force.join('、'):'',g.prevent.length?'防止受伤 '+g.prevent.join('、'):''].filter(Boolean).join('　');
 return '<div class="loadout"><strong>装备与空槽合计　'+gearDelta(g.delta)+'</strong>'+delta+sets+
 (guard?'<p class="hint">'+esc(guard)+'</p>':'')+g.issues.map(m=>'<p class="locked">'+esc(m)+'</p>').join('')+'</div>';
}
function condition(c){
 const {effective:actual,health:h,loadout:g,food_need:need}=ins.cats.find(x=>x.id===c.id);
 const row=actual.map((n,i)=>labels[i]+' '+n).join('　');
 const gear=Object.entries(g.items).map(([k,entry])=>{
   const item=c.equipped_items?.[k]||{name:entry.name};
   const details=[gearNames[k],item.name,item.status?'状态 '+item.status:'',item.durability>=0?'耐久 '+item.durability:'',item.str_aux||''].filter(Boolean).join(' · ');
   return '<div class="split gear-item"><span>'+esc(details)+'<small>生效 × '+entry.repeat+'　'+gearDelta(entry.delta)+'</small></span>'+(c.away?'':'<button class="mini" data-takeoff="'+esc(k)+'" data-id="'+c.id+'">卸下</button>')+'</div>';}).join('');
 const bag=(s.supply_items||[]).map((item,i)=>[i,item]).filter(([,item])=>!h.locked[data.equipment[item.name]?.kind]);
 const equip=c.away||!bag.length?'':'<div class="row"><select aria-label="补给库存" id="gearPick" style="max-width:100%">'+opts(bag.map(([i,o])=>[i,gearText(o)]))+'</select><button class="mini" data-equip="'+c.id+'">穿戴或替换</button></div>';
 return '<div class="stack"><h3>当前有效属性</h3><p class="hint">出征等级 '+(c.expedition_level||0)+' · 最高出征记录 · 幕 / 章节 / 难度　'+(c.best_run||[0,0,0]).join(' / ')+'</p><div>'+esc(row)+'</div><div class="hint">衰老阶段 '+c.stage+'　·　'+(c.hungry?'饥饿':'已饱')+'　·　需粮 '+need+'　·　伤病 '+esc(injuryText(c))+'</div>'+medical(c,h)+'<h3>随身装备</h3>'+(gear||'<span class="hint">暂无装备</span>')+loadoutPanel(g)+equip+'</div>';
}
function catTable(cats,full=false){
 if(!cats.length)return '<p class="empty">这里还没有猫咪</p>';
 return '<div class="tablewrap"><table><thead><tr><th>猫咪</th><th>日龄</th><th title="力量、敏捷、体质、智力、速度、魅力、幸运">七维底值</th><th>近交系数</th>'+(full?'<th>位置</th><th>伤病</th><th>疾病</th><th>技能</th>':'')+'</tr></thead><tbody>'+cats.map(c=>'<tr data-cat="'+c.id+'"><td><div class="cat">'+avatar(c.id)+'<button data-cat="'+c.id+'"><strong>'+esc(c.name)+' '+['♂','♀','⚥'][c.sex]+'</strong></button></div></td><td>'+c.age+(c.frozen?' · 冻结'+(c.frozen_day!=null?' D'+c.frozen_day:''):'')+'</td><td><div class="scores">'+c.stats.map(n=>'<span class="'+(n===7?'seven':n<4?'low':'')+'">'+n+'</span>').join('')+'</div></td><td>'+pct(c.f)+'</td>'+(full?'<td>'+esc(c.pending?'待接纳':c.away?'出征中':roomLabel(c.room))+'</td><td>'+esc(injuryText(c))+'</td><td>'+esc(c.diseases.join(', ')||'—')+'</td><td>'+esc(c.active.concat(c.passive).join(', ')||'—')+'</td>':'')+'</tr>').join('')+'</tbody></table></div>';
}
function pairPanel(){
 const cats=residents().filter(c=>c.room===room);
 if(cats.length<2)return '<div class="card"><h2>配对分析</h2><p class="empty">同房至少需要两只猫。</p></div>';
 if(!duo.every(i=>cats.some(c=>c.id===i))||duo.length!==2||duo[0]===duo[1])duo=cats.slice(0,2).map(c=>c.id);
 const select=(i,j)=>'<div>'+avatar(i)+'<select aria-label="亲本 '+(j+1)+'" data-duo="'+j+'">'+opts(cats.map(c=>[c.id,c.name+' '+['♂','♀','⚥'][c.sex]]),i)+'</select></div>';
 return '<section class="card"><div class="split"><h2>配对分析</h2><span class="chip">初次发起</span></div><div class="duo">'+select(duo[0],0)+icon('heart',23)+select(duo[1],1)+'</div><div id="odds"></div></section>';
}
function studyPanel(){
 const parts={},seen=new Set();
 for(const id of [...duo].sort((a,b)=>a-b))for(const [slot,value] of Object.entries(byId(id).parts).sort()){
  const kind=slot.replace(/[1-4]$/,'');
  const tags=data.parts[kind]?.[value];
  const group=slot.replace(/[12]$/,'1').replace(/[34]$/,'3');
  if(!tags||tags.includes('birth_defect')||seen.has(group))continue;
  parts[slot]=value;seen.add(group);
 }
 const spec={parts,active:[],passive:[],diseases:[],inherited_only:false,no_defects:false,no_diseases:false,min_sevens:0,samples:1024,seed:42};
 return '<details id="joint"><summary>多变异与技能联合实验</summary><div class="traitList">'+
  '<p>按单只假设出生抽样，全部条件须同时成立。默认按亲本编号从小到大，每组取首个变异。切换亲本会重置条件，比较方案时请固定同一份条件与种子。</p>'+
  '<small>active、passive、diseases 填大写名称，如 ["BLOCK"]。inherited_only 只计亲本传递。no_defects 排除部位缺陷，no_diseases 排除疾病。min_sevens 是至少几项底值为 7。</small>'+
  '<textarea id="studySpec" aria-label="联合实验条件" spellcheck="false">'+esc(pretty(spec))+'</textarea>'+
  '<div class="row"><button data-act="study">开始联合实验</button><small>1–8192 只 · 不消耗场景随机数</small></div>'+
  '<div id="studyResult" aria-live="polite"></div></div></details>';
}
async function runStudy(){
 const panel=$('#studyResult'),input=$('#studySpec');
 panel.textContent='';
 const study=JSON.parse(input.value);
 if(!study)throw Error('请填写联合实验条件');
 panel.textContent='正在抽样…';
 input.readOnly=true;
 try{
  const out=(await api('pair',{state:s,first:duo[0],second:duo[1],study})).study;
  if(panel!==$('#studyResult'))return;
  const prior=out.parts_before_extra,pc=v=>(100*v).toPrecision(4)+'%';
  panel.innerHTML='<strong>同时命中 '+out.hits+' / '+out.parameters.samples+' · '+pc(out.rate)+'</strong>'+
   '<p>95% Wilson 区间 '+out.wilson95.map(pc).join(' – ')+'</p>'+
   (prior.groups.length?'<p>仅目标部位同时继承，额外缺陷前 '+pc(prior.joint)+'</p>':'')+
   '<p>额外部位缺陷触发率 '+pc(prior.extra_trigger)+'</p>'+
   '<p>全部样本按最终变异组数统计</p>'+out.mutation_groups.map((n,i)=>n?'<div class="statline"><span>'+i+' 组</span><b>'+n+' 只</b></div>':'').join('')+
   '<small>区间只反映抽样误差。零命中仍可能是稀有结果，配成率、窝数和留存需另算。</small>';
 }catch(e){panel.textContent=e.message;throw e}finally{input.readOnly=false}
}
function offspringPanel(p){
 const o=p.offspring;
 const chance=x=>x===0?'0%':x===1?'100%':x<.001?(x*100).toPrecision(3)+'%':x>.999?'>99.9%':pct(x);
 const name=i=>esc(byId(i).name)+' #'+i;
 const parentNames=slot=>new Set(duo.flatMap(id=>byId(id)[slot]).map(k=>slot==='active'?k.replace(/\d+$/,''):k));
 const row=v=>{
  const label=esc(v.label)+(v.label===v.name?'':' <small>'+esc(v.name)+'</small>');
  const pieces=duo.filter(i=>v.parents[i]).map(i=>name(i)+' '+chance(v.parents[i]));
  if(v.share)pieces.push('其中共享保留 '+chance(v.share));
  if(v.starter)pieces.push('默认 '+chance(v.starter));
  if(v.granted)pieces.push('疾病授予 '+chance(v.granted));
  if(v.extra)pieces.push('额外疾病 '+chance(v.extra));
  return '<div class="traitRow"><span>'+label+'</span><b>'+chance(v.inherited)+'</b><b>'+chance(v.present)+'</b><small>'+pieces.join(' · ')+'</small></div>';
 };
 const section=(slot,label)=>{
  const names=parentNames(slot);
  const show=v=>names.has(v.name)||v.inherited>0||v.granted>0;
  const main=o[slot].filter(show),rest=o[slot].filter(v=>!show(v)&&v.present>0);
  const heading='<div class="traitRow"><strong>'+label+'</strong><small>亲本传递</small><small>最终拥有</small></div>';
  return heading+(main.map(row).join('')||'<p class="hint">没有可直接传递的项目</p>')+
   (rest.length?'<details><summary>'+(slot==='active'?'其他默认主动':'其他额外疾病')+' · '+rest.length+'</summary>'+rest.map(row).join('')+'</details>':'');
 };
 const dist=(amount,unit)=>amount.map((q,i)=>i+unit+' '+chance(q)).join('　');
 const roles=o.roles.map(v=>name(v.mother)+' 作为母方 '+chance(v.probability)).join(' · ');
 const info=p.success_first.every(x=>x===0)||!p.expected_litter?'<p class="notice">当前条件下这对猫无法直接产仔。以下仅显示假设出生后的分布。</p>':'';
 return '<details id="offspring"><summary>单只幼猫的遗传结果</summary><div class="traitList">'+info+
  '<p class="hint">'+roles+'。按出生时统计，未扣除留存裁减。亲本传递计入最终保留的技能共享，最终拥有还包括默认、疾病授予或额外疾病。</p>'+
  '<strong>七维底值</strong><div class="traitStats">'+labels.map((k,i)=>'<div><small>'+k+'</small><b>'+chance(o.seven[i])+'</b><small>'+fmt(o.mean[i])+'</small></div>').join('')+'</div>'+
  '<small>上行为该项达到 7 的概率，下行为平均底值</small>'+
  '<p>亲本传递主动数<br>'+dist(o.inherited_active_count,' 项')+'</p>'+section('active','主动技能')+
  section('passive','被动技能')+'<p>出生疾病数<br>'+dist(o.disease_count,' 项')+'</p>'+section('diseases','疾病')+
  '<small>各行是单项概率。同一幼猫可拥有多项，跨行相加不代表至少命中一项的概率。</small></div></details>'+studyPanel();
}
async function report(){
 if(!$('#odds'))return;
 const panel=$('#odds');
 const p=await api('pair',{state:s,first:duo[0],second:duo[1]});
 if(panel!==$('#odds'))return;
 const name=i=>esc(byId(duo[i]).name);
 $('#odds').innerHTML=[0,1].map(i=>'<div class="statline"><span>'+name(i)+' → '+name(1-i)+' 接受率</span><b>'+pct(p.acceptance[i])+'</b></div><div class="bar"><i style="width:'+pct(p.acceptance[i])+'"></i></div>').join('')+
 '<div class="pairbox"><div><small>左方发起配成率</small><b>'+pct(p.success_first[0])+'</b></div><div><small>单只全 7 概率</small><b>'+pct(p.perfect)+'</b></div><div><small>配成后平均幼猫数</small><b>'+fmt(p.expected_litter)+' 只</b></div><div><small>后代近交系数</small><b>'+pct(p.f)+'</b></div></div><p class="hint">配成率包含同房竞争。全 7 概率以成功出生为条件，未扣除全屋裁减。</p><details><summary>查看概率明细</summary><p>双方首次选中率 '+p.selection.map(pct).join(' / ')+'</p><p>零胎、一胎、双胎 '+p.litter.map(pct).join(' / ')+'</p><p>主动 / 第二主动 / 被动触发率 '+[p.inheritance.active,p.inheritance.second,p.inheritance.passive].map(pct).join(' / ')+'</p><p>方向权重 '+p.weights.map(fmt).join(' / ')+' · 舒适系数 '+fmt(p.comfort)+'</p></details>'+offspringPanel(p);
}
function roomStats(){
 const z=ins.rooms[room].effects;
 return '<div class="row"><span class="chip">占位 '+z.count+' · 含遗体 '+z.bodies+'</span>'+['Comfort','Stimulation','Health','Evolution','Appeal'].map(k=>'<span class="chip">'+fields[k]+' '+fmt(z[k]||0)+'</span>').join('')+'</div>';
}
function overview(){
 let last=history.at(-1)?.summary;
 return hero()+metrics()+(last?'<section class="card split"><span>上一晚　配成 <b>'+last.pairs+'</b> 对　出生 <b>'+last.born+'</b> 只　留下 <b>'+last.kept+'</b> 只　死亡 <b>'+last.deaths+'</b> 只</span><button class="link" data-tab="history">查看记录 →</button></section>':'')+
 '<div class="cols"><section class="card"><div class="split"><h2>房间成员</h2><button class="link" data-tab="rooms">调整家具 →</button></div>'+roomTabs()+'<hr>'+roomStats()+'<div style="height:10px"></div>'+catTable(residents().filter(c=>c.room===room))+'<p class="hint">点击猫咪查看详情。底值按力、敏、体、智、速、魅、运排列。</p></section>'+pairPanel()+'</div>'+retentionPanel();
}
const desc=(e,rare=false)=>Object.entries(e).filter(([,v])=>v).map(([k,v])=>esc(fields[k]||k)+' '+(v>0?'+':'')+fmt(rare?2*v:v)).join(' · ')||'无额外数值';
function furniture(){
 const z=ins.rooms[room].effects,frank=s.frank,task=data.frank[frank.index];
 const choices=Object.entries(data.upgrades).filter(([k,v])=>!s.upgrades.includes(k)&&s.upgrades.includes(v.prereq));
 const items=s.rooms[room].items;
 return '<div class="card"><div class="split"><h2>'+s.house+'　·　房间配置</h2><button data-tab="blueprint">查看全屋布局</button><button data-act="clean">清理排便 ('+(s.rooms[room].waste+items.filter(k=>k==='poop').length)+')</button></div>'+roomTabs()+'<hr>'+roomStats()+'<div id="layout"></div></div><div class="cols"><section class="card"><div class="split"><h2>已布置 · '+items.length+'</h2><small>按给定清单计算</small></div><div class="list">'+items.map((id,i)=>'<div class="split"><div><b>'+(i+1)+' · '+(isRare(i)?'稀有 · ':'')+esc(data.furniture[id].name)+'</b><p class="hint">'+desc(data.furniture[id].effects,isRare(i))+'</p></div><button class="mini" data-store="'+i+'">收入库存</button></div>').join('')+'</div><hr><div class="stack"><h3>选择家具</h3><input id="filter" placeholder="搜索中文名、效果或 ID"><select id="item" size="6" aria-label="家具目录"></select><label><input type="checkbox" id="itemRare"> 稀有品质 · 正负效果均翻倍</label><div class="hint" id="itemInfo"></div><div class="row"><button data-act="place" class="primary">从库存放置</button><button data-act="supply">实验补充并放置</button></div><p class="hint">读取原版 646 条定义。已删除条目停用，实验补充不消耗资源。上方试排只检查清单中的家具。</p></div></section>'+
 '<div class="stack"><section class="card stack"><h2>房型与扩容</h2><p>Frank 进度　'+(task?frank.favor+' / '+task.cost:'已完成')+'</p><p class="hint">'+(frank.pending.length?'次晨启用 '+esc(frank.pending.join(', ')):'正常扩房通过赠送退休猫推进。可直接设置实验条件。')+'</p><select id="upgrade">'+opts(choices.map(([k,v])=>[k,v.set_house||roomLabel(v.unlock_room)]))+'</select><button data-act="upgrade" '+(choices.length?'':'disabled')+'>直接解锁所选项</button><hr><p>限额阈值 '+data.limits[s.house].threshold+'　·　上限 '+data.limits[s.house].max_limit+'</p></section><section class="card"><h2>房间结算量</h2>'+Object.entries(z).map(([k,v])=>'<div class="statline"><span>'+esc(fields[k]||({count:'房内计数',net:'净舒适',k:'舒适系数','H+':'正健康','H-':'负健康绝对值'}[k])||k)+'</span><b>'+fmt(v)+'</b></div>').join('')+'<details><summary>房效来源</summary><pre>'+esc(pretty(ins.rooms[room].sources))+'</pre></details></section></div></div>';
}
const isRare=i=>s.rooms[room].rare_indices?.includes(i)||false;
async function showLayout(){
 const panel=$('#layout'),pl=await api('layout',{state:s,room});
 if(!panel.isConnected)return;
 const items=s.rooms[room].items;
 const title=i=>esc(data.furniture[items[i]].name);
 const missing=pl.unplaced.map(i=>(i+1)+' · '+title(i)).join('，');
 const mode={archive:'归档坐标',archive_restored:'已恢复占地 · 复摆受限',archive_unverified:'沿用归档 · 复摆受限',check:'指定坐标',greedy:'自动试排',partial:'部分试排',empty:'空房间'};
 const cats=residents().filter(c=>c.room===room);
 const walk=ins.rooms[room].movement_allowed;
 const walkers=cats.map(c=>[c.id,c.name+(c.cell?'　'+c.cell.join(',')+(c.facing===1?' →':c.facing===-1?' ←':''):'')]);
 const spots=pl.spawn_cells.map(p=>[p.join(','),'格 '+p.join(', ')]);
 const candidates=pl.bulldozer_candidates;
 const count=i=>pl.dependents[i]?.length||0;
 const least=Math.min(...candidates.map(count));
 const first=candidates.filter(i=>count(i)===least).map(i=>i+1);
 const supports=Object.entries(pl.dependents).map(([i,ids])=>'<span class="chip">#'+(Number(i)+1)+' 支撑 '+ids.map(j=>'#'+(j+1)).join('、')+'</span>');
 const reason={clearance:'预留格越过禁放区',reserved:'占地在禁放区',support:'缺少支撑',outside:'超出边界',occupied:'与家具重叠',waste_boundary:'排泄物位于禁放区',waste_overlap:'排泄物与实心格重叠',waste_support:'排泄物下方无支撑'};
 const diagnostics=pl.issues?.length?'<details class="diagnostics"><summary>复摆限制 · '+pl.issues.length+' 个位置</summary>'+
   pl.issues.map(v=>'<div>#'+(v.index+1)+' '+title(v.index)+'　['+v.cell.join(', ')+']　'+esc(reason[v.code]||v.code)+'</div>').join('')+'</details>':'';
 const grid=pl.grid.map((line,y)=>line.map((n,x)=>{
   const here=cats.filter(c=>c.cell?.[0]===x+1&&c.cell[1]===pl.height-y);
   const waste=pl.collision_grid[y][x]===5;
   const label=[waste?'排泄物':'',(x+1)+','+(pl.height-y),n>0?title(n-1):'',...here.map(c=>esc(c.name))].filter(Boolean).join(' · ');
   return '<i class="'+(waste?'waste ':'')+(n<0?'edge ':'')+(here.length?'occupied':'')+'" title="'+label+'"'+(n>0?' style="background:hsl('+((n*127+90)%360)+' 60% 85%)"':'')+'>'+(n>0?n:'')+'</i>';
 }).join('')).join('');
 panel.innerHTML='<hr><div class="split"><h3>空间试排　'+pl.width+' × '+pl.height+'</h3><span>'+mode[pl.mode]+' · 占用 '+pl.used+' / '+pl.capacity+' 格</span></div>'+
 '<div class="floor" style="--columns:'+pl.width+'">'+grid+'</div>'+
 (missing?'<p class="unplaced">'+(pl.mode.startsWith('archive')?'保留原位，按当前规则无法重新放置　':'本次未排入　')+missing+'</p>':'')+
 diagnostics+'<p class="hint">编号对应家具清单，紫点为猫上次停留的位置，棕色标记为排泄物。试排暂不翻转。未排入的家具仍参与数值实验，可收入库存以排除。</p>'+
 '<div class="row">'+supports.join('')+'</div>'+
 (ins.rooms[room].effects.Bulldozer?'<p>推土机 · '+(first.length?'首次优先拆除 '+first.join('、')+' 号中的一件':'无可拆除家具')+(pl.fits||pl.mode==='archive_restored'?'':'（支撑关系不完整）')+'</p>':'')+
 (items.length?'<details class="adjust"><summary>编辑坐标</summary><p class="hint">按家具编号依次填写左下角 [列, 行]。左下第一格为 [1,1]，不含支撑脚。新增家具后会重新试排。</p><textarea id="anchors" aria-label="家具坐标">'+esc(JSON.stringify(pl.anchors))+'</textarea><button data-act="arrange">保存布局</button></details>':'')+
 '<hr><div class="split"><h3>室内走动 · '+(walk?'允许':'受限')+'</h3><small>落脚点 · '+mode[pl.spawn_mode]+' · '+spots.length+' 格</small></div>'+
 (cats.length&&spots.length?'<div class="row"><select id="walker" aria-label="尝试走动的猫">'+opts(walkers)+'</select><select id="destination" aria-label="目标落脚点">'+opts(spots)+'</select><button data-act="walk">尝试走动</button></div><p class="hint">只检验房效和目标格。未计算寻路时间，玩家调房不受限制。</p>':'<p class="hint">需要在家成员和可用落脚格。</p>');
}
function fillItems(){
 const q=$('#filter').value.toLowerCase();
 $('#item').innerHTML=opts(Object.entries(data.furniture).filter(([k,v])=>!v.removed&&(k+' '+v.name.replaceAll('\u200b','')+' '+desc(v.effects)).toLowerCase().includes(q)).map(([k,v])=>[k,v.name+'　'+desc(v.effects)+'　×'+(s.inventory[k]||0)+(s.rare_furniture?.[k]?'　稀有 ×'+s.rare_furniture[k]:'')]));
 $('#item').selectedIndex=0;itemInfo();
}
function itemInfo(){
 const k=$('#item').value,v=data.furniture[k],el=$('#itemRare');
 el.disabled=!v||v.can_be_rare===false;
 if(el.disabled)el.checked=false;
 const count=(el.checked?s.rare_furniture:s.inventory)?.[k]||0;
 $('#itemInfo').textContent=v?k+' · '+(el.checked?'稀有':'普通')+'库存 '+count+' · '+desc(v.effects,el.checked):'没有匹配的家具';
 $('[data-act="place"]').disabled=!count;
 $('[data-act="supply"]').disabled=!v;
}
function roster(){
 return '<section class="card"><div class="split"><h2>全部个体 · '+s.cats.length+'</h2><button data-act="newcat" class="primary">添加实验猫</button></div><p class="hint">点击行编辑七维、繁殖参数、技能或房间，安排出征与回家。编辑只影响内存中的模拟状态。</p>'+catTable(s.cats,true)+'</section>'+
 (s.graveyard.length?'<section class="card stack"><h2>家中遗体 · '+s.graveyard.length+'</h2><p class="hint">遗体会影响连续缺粮和次晨排泄物。清理不删除谱系。</p>'+
 s.graveyard.map(g=>'<div class="split"><span>#'+g.id+'　'+esc(roomLabel(g.room))+'　'+(g.day===-1?'日期未登记':'记录日 D'+g.day)+'　'+({age:'衰老',fight:'冲突',starvation:'饥饿'}[g.cause]||'原因未知')+'</span><button data-clearbody="'+g.id+'">清理遗体</button></div>').join('')+'</section>':'');
}
const eventNames={sidequest_marked:"任务装备达标",sidequest_issued:"博士发布委托",sidequest_closed:"博士任务结算",reward_overflow:"满仓暂存",cargo_wear:"装备状态",cargo_stored:"返家入库",trash_cleared:"清空弃置栏",adventure_failed:"冒险失败",recovery_pick:"装备回收抽选",recovery_collect:"取回物资",recovery_visit:"回收处对话",modifier_reward:"针剂奖励",steven_credit:'史蒂文任务计数',boss_victory:'首领胜利记录',adventure_complete:'冒险成功',chapter:'章节通关',story_unlock:'家园解锁',npc_available:'新联系人',queued_dialog:'对话加入队列',dialog_finished:'完成对话',popup_closed:'已读提示',class_chapter:'通关与职业对话',class_unlock:'解锁职业',collar_buy:'购入空白项圈',begin_accepting:'开始收猫',quest_reward:'任务领奖',quest_favor:'交猫进度',jack_available:'杰克可用',jack_registered:'登记杰克教程',jack_dialog:'杰克对话',food_notice:'进食提示',dawn_retire:"归队退休",ill_rejected:'未写入疾病',homecoming:'成员返家',lost:'未归队',walk:'室内走动',bulldozer_empty:'无可拆除家具',delivery:'家具入库',tutorial_gift:'教程赠礼',dialog_choice:'抽取对话',npc_coins:'任务金币',layout_update:'应用摆放记录',tracy_reward:'补给商店升级',deposit:'排便落点',waste_full:'排便无空位',shop_roll:'抽取商品',stock:'商店上架',class_roll:'职业抽取',invitations:'次晨来猫判定',positions:'房间落脚点',decay:'遗体消失',season:'季节更替',aux_draw:'次随机流',donor:'访客来源',morning_prefix:'晨档随机消耗',name_roll:'姓名重抽或特殊来源',departure:'访客离开',pair:'尝试配对',litter:'窝数判定',birth:'出生与遗传',candidate:'幼猫留存',quota:'全屋限额',bond:'好感变化',feed:'喂食',waste:'排便',suppressed:'禁止配对',rejection:'拒绝',no_target:'无目标',fight_check:'冲突检定',fight:'打架',progress:'存档完成度',cover_mutation:'封面猫变异',quiet:'平静的一夜',revenge:'恋人死亡引发敌意',immune:'免疫受伤',injury:'受伤',heal:'治疗',ill:'患病',cure:'清除疾病',mutation:'环境变异',age:'衰老',death:'死亡',visitor:'来猫',upgrade:'扩房',removed:'移除',action:'场景行动',grant:'实验赋予',locker_upgrade:'仓库扩建',locker_transfer:'装备转移',journey:'出征履历',storage:'超过储粮上限',weather:'天气',boss:'倒计时',bulldozer:'推土机'};
function record(){
 if(!history.length)return '<section class="card empty">尚未产生过夜记录。<br><button class="link" data-tab="overview">返回总览推演 →</button></section>';
 const e=history[sel],v=e.summary, retentionEvent=e.events.find(x=>x.type==='quota'), cats=i=>esc(byId(i)?.name||'#'+i);
 const line=x=>x.type==='sidequest_marked'?'#'+x.id+' · '+esc(missionName(x.item))+' · '+esc(chapterNames[x.chapter]||x.chapter):x.type==='steven_credit'?x.favor+' / '+x.target:x.type==='visitor'?(x.template?esc(data.visitors[x.template].name):'普通')+' · 吸引 '+x.appeal+' · 底值 '+x.stats.join(' '):x.type==='dawn_retire'?(x.applied?'已退休':'名单无此猫，跳过'):x.type==='ill_rejected'?esc(x.disease)+' · '+(x.reason==='full'?'两槽已满':'重复或无效')+' · 抽取 '+x.attempts+' 次':x.type==='ill'||x.type==='cure'?esc(x.disease)+' · 疾病槽 '+(x.slot-1)+(x.unequipped?' · 触发卸装':''):x.type==='bulldozer'?esc(data.furniture[x.item]?.name)+' · 当晨吸引 +100':x.type==='walk'?(x.blocked?'受限':'已移动'):x.type==='stock'?esc(x.shop)+' · '+x.offers.length+' 件':x.type==='shop_roll'?esc(x.item)+' · 抽取 '+x.attempts+' 次':x.type==='deposit'?esc(x.room)+' · '+x.cell.join(', '):x.type==='invitations'?(x.mercy?'保底':'常规')+' · 可用 '+x.eligible+' · 来猫 '+x.count+' · 余粮 '+x.food+' · 首只特殊概率 '+visitorPct(x.special):x.type==='positions'?esc(x.room)+' · '+x.cells+' 格 · '+x.positions.length+' 只':x.type==='pair'?(x.accepted?'配成':'未配成'):x.type==='candidate'?(x.kept?'留下':'被裁'):x.type==='litter'?x.count+' 只':x.type==='birth'?'底值 '+x.stats.join(' '):x.type==='food_notice'?({eatCat:'食用遗体',eatPoop:'食用排泄物',starve:'饿死',hungry:'首次缺粮'}[x.kind]):x.type==='feed'?(x.starved?'饿死':x.substitute==='corpse'?'食用遗体 #'+x.body+(x.removed?' · 移除':' · 保留'):x.substitute==='waste'?'食用排泄物 · 仍饥饿':x.hungry?'首次缺粮':'消耗 '+x.paid+(x.auto?' · 自动喂食 '+x.auto:'')):x.type==='quota'?'留 '+x.kept+' / '+x.candidates:x.type==='fight_check'?pct(x.p):'';
 return '<section class="card stack"><div class="split"><h2>过夜明细</h2><select id="night">'+opts(history.map(({summary:q},i)=>[i,'第 '+q.day+' → '+q.morning+' 天']),sel)+'</select></div><div class="row">'+[['配成',v.pairs],['出生',v.born],['名额',v.quota],['留下',v.kept],['全 7',v.perfect],['冲突',v.fights],['死亡',v.deaths],['来猫',v.arrivals],['新变异',v.mutations],['缺粮',v.hungry],['食用排泄物',v.ate_waste],['食用遗体',v.ate_remains],['饿死',v.starved],['随机调用',v.draws]].map(([n,a])=>'<span class="chip">'+n+' '+a+'</span>').join('')+'</div><div class="row"><button data-act="restore">从这天早晨续跑</button><button data-act="log">导出本晚记录</button></div></section>'+(retentionEvent?.distribution?'<section class="card stack">'+retentionResult(retentionEvent,true)+'</section>':'')+'<div class="card stack"><div class="split"><h2>事件序列</h2><select id="phase">'+opts([['','全部阶段'],...Array.from(new Set(e.events.map(x=>x.type)),k=>[k,eventNames[k]||k])])+'</select></div><p class="hint">行尾数字是随机游标。展开查看原始概率、亲本编号、筛选结果与写入值。</p>'+e.events.map(x=>'<details class="event" data-type="'+esc(x.type)+'"><summary>'+esc(eventNames[x.type]||x.type)+'　'+(x.ids||[x.id]).filter(Boolean).map(cats).join(' × ')+'　'+line(x)+' <small> · '+x.draw+'</small></summary><pre>'+esc(pretty(x))+'</pre></details>').join('')+'</div>';
}
function streamReport(r){
 if(r.stream!=='aux')return '';
 const first=(v,k)=>v.first_difference[k]?'D'+v.first_difference[k]:'—';
 return '<h3>次流影响 · 对照种子 '+r.comparisons[0].seed+'</h3><p class="hint">显示各组首次与首组不同的入夜日号。配对含尝试及接受，出生比较亲本和窝数，留存比较标记和七维。横线表示未观察到差异。</p><div class="tablewrap"><table><thead><tr><th>次种子</th>'+(r.start!=null?'<th>已比晚数</th>':'')+'<th>首只受影响来猫 · 取向</th><th>配对</th><th>出生</th><th>留存</th><th>主流末态</th></tr></thead><tbody>'+
 r.comparisons.map(v=>{const a=v.orientations[0];return '<tr>'+[v.seed,...(r.start!=null?[v.evaluated+' / '+r.nights+(v.stop?' · D'+v.stop.day+' 中止':'')]:[]),a?'#'+a.id+' · '+a.value.toFixed(6):'未触发',...['pair','birth','kept','main'].map(k=>first(v,k))].map(x=>'<td>'+x+'</td>').join('')+'</tr>'}).join('')+'</tbody></table></div>'
}
function experiments(){
 const r=results;
 return '<section class="card stack"><h2>从当前家园独立采样</h2><div class="options"><label>改变的随机流<select id="stream">'+opts([['main','主流'],['aux','仅次流']],r?.stream??'main')+'</select></label><label>起始种子<input id="seed" type="number" value="'+(r?.rows[0].seed??42)+'"></label><label>组数<input id="count" type="number" min="1" max="512" value="'+(r?.rows.length??50)+'"></label><label>每组晚数<select id="many">'+numOpts([1,3,7,14,30],r?.duration??1)+'</select></label><button data-act="batch" class="primary">运行实验</button></div><p class="hint">仅次流模式固定主流起点，比较来猫取向对后续养成的影响。未触发这类事件时结果可完全相同。实验不推进当前家园。网页单批最多 2,000 个模拟夜。</p></section>'+
 (r?'<section class="card stack"><div class="split"><h2>样本结果 · '+(r.stream==='aux'?'次流':'主流')+' '+r.rows.length+' 组</h2><button data-act="results">导出结果</button></div><div class="row">'+[['平均出生','born'],['平均留下','kept'],['平均全 7','perfect'],['平均死亡','deaths'],['平均消耗','consumed']].map(([k,v])=>'<span class="chip">'+k+' '+fmt(r.means[v])+'</span>').join('')+'</div>'+streamReport(r)+histogram(r.rows)+'<div class="tablewrap"><table><thead><tr><th>种子</th><th>配成</th><th>出生</th><th>留下</th><th>全 7</th><th>死亡</th><th>期末在家</th></tr></thead><tbody>'+r.rows.map(v=>'<tr>'+[v.seed,v.pairs,v.born,v.kept,v.perfect,v.deaths,v.residents].map(n=>'<td>'+n+'</td>').join('')+'</tr>').join('')+'</tbody></table></div></section>':'');
}
function histogram(rows){
 const bins={};for(const r of rows)bins[r.kept]=(bins[r.kept]||0)+1;
 return '<div><h3>各组累计留存分布</h3>'+Object.entries(bins).map(([n,v])=>'<div class="statline"><span>'+n+' 只</span><b>'+v+' 组　'+pct(v/rows.length)+'</b></div><div class="bar"><i style="width:'+pct(v/rows.length)+'"></i></div>').join('')+'</div>';
}
function shops(){
 const sh=s.shops;
 if(!sh)return collarPanel()+'<section class="card empty">当前场景未启用商店。<br><button data-act="openShops">加入两家商店，次晨开始营业</button></section>';
 const shelf=(id,title,subtitle)=>{
  const offers=sh[id].map((v,i)=>{
   const f=data.furniture[v.name];
   const title=v.kind==='food'?v.amount+' 份口粮':v.kind==='collar'?'空白项圈':v.kind==='furniture'?f?.name||v.name:v.name;
   const text=(v.serial?(v.bonus_rare?'稀有奖励':'特别商品')+' #'+esc(v.serial)+' · ':'')+(v.kind==='furniture'&&f?desc(f.effects,v.rare):v.kind==='item'?('补给 · '+(v.durability>=0?'耐久 '+esc(v.durability):'无耐久消耗')+(v.str_aux?' · '+esc(v.str_aux):'')):v.kind==='food'?'计入家园口粮':'计入项圈库存');
   return '<div class="split"><div class="wrap"><b>'+(v.rare?'稀有 · ':'')+esc(title)+'</b><p class="hint">'+text+'</p></div><button class="mini" data-buy="'+id+'" data-index="'+i+'" '+(v.sold||s.coins<v.cost?'disabled':'')+'>'+(v.sold?'售罄':v.cost+' 金币')+'</button></div>';
  });
  return '<section class="card"><h2>'+title+'</h2><p class="hint">'+subtitle+'</p><div class="list">'+(offers.join('')||'<p class="hint">推演一晚生成货架</p>')+'</div></section>';
 };
 const supplies=Object.entries(s.supplies||{}).map(([k,v])=>'<span class="chip">'+esc(k)+' × '+v+'</span>').join('');
 return '<div class="metrics">'+metric('shops','可用金币',s.coins,' 枚','#fff1d9','#ae7922')+
  metric('rooms','家具库存',Object.values(s.inventory).reduce((a,b)=>a+b,0),' 件','#dcf2e8','#3e856b')+
  metric('cats','空白项圈',ins.collars.count,' 个','#ede8fb','#7563ad')+
  metric('overview','口粮',s.food,' 份','#ffe8e3','#ba6c57')+'</div><div class="cols">'+
  shelf('tracy','特蕾茜 · 补给','等级 '+(sh.tracy_level??Math.min(20,sh.specials.length))+' · 每日更新，任务进度 '+(sh.favor||0)+'，特别商品池 '+sh.specials.length+' 件。每周有一次特别日。')+
  shelf('jack','杰克 · 家具','等级 '+(sh.jack_level||0)+' · 每周刷新，稀有奖励计数 '+(sh.jack_rare_level||0)+'。')+
  '</div>'+collarPanel()+'<section class="card stack"><div class="split"><h2>补给库存</h2><button data-tab="rooms">布置家具 →</button></div><div class="row">'+(supplies||'暂无补给道具')+'</div><p class="hint">购买只改变模拟场景。装备与消耗品暂按原版编号记录，稀有家具单独保存在场景中。抽取次数与候选类别可在过夜记录中查看。</p></section>';
}
function settings(){
 const opt=s.options;
 return '<div class="cols"><section class="card stack"><h2>实验条件</h2><p class="hint">场景只在浏览器中推演，不访问游戏存档。</p><div class="options"><label>现有口粮<input id="food" type="number" min="0" value="'+s.food+'"></label><label>基础储量<input id="capacity" type="number" min="0" value="'+s.base_storage+'"></label><label>次晨最少来猫<input id="minimum" type="number" min="0" max="6" value="'+(s.min_strays_tomorrow??1)+'"></label><label>主流种子<input id="reseed" type="number" step="1" placeholder="沿用"></label><label>次流种子<input id="auxSeed" type="number" step="1" placeholder="沿用"></label></div><p class="hint">次流影响特定来猫的取向。留空沿用当前状态。填写主流时会清除自动推定的次流，保留手动指定的次流。</p><div class="settings">'+[['grant_on_return','回家前赋予可遗传内容（默认关闭）'],['visitors','生成来猫并抽取次晨落脚点'],['mercy_allowed','低于 3 只可用成年猫时保底（首领日始终允许）'],['auto_admit','将次晨来猫自动接入主房'],['morning_prefix','关闭天气时仍消耗天气随机数'],['weather','启用跨月天气结算'],['poop_next_morning','让排便在次晨生效'],['bulldozer','启用推土机拆除与掉落试排']].map(([k,title])=>'<label><input type="checkbox" id="'+k+'" '+((k==='visitors'?opt[k]==='model':k==='mercy_allowed'?(s[k]??true):['auto_admit','morning_prefix'].includes(k)?s[k]:opt[k])?'checked':'')+'>'+title+'</label>').join('')+'</div><button data-act="settings" class="primary">应用设置</button><hr><h3>预定行动</h3><textarea id="schedule" spellcheck="false">'+esc(pretty(s.actions))+'</textarea><button data-act="schedule">保存行动表</button><p class="hint">按日号排序执行，过期行动不执行。可在猫咪档案中安排出征及回家。</p><details><summary>编辑完整场景 JSON</summary><textarea id="raw" style="height:380px">'+esc(pretty(s))+'</textarea><button data-act="raw">校验并替换场景</button></details></section>'+
 '<section class="card stack"><h2>可复现性</h2><div class="hint">主流已抽 '+s.rng.draws+' 次 · '+esc(s.schema)+'<br>次流'+(s.rng_aux?'已抽 '+s.rng_aux.draws+' 次 · '+(s.aux_derived?'从主流推定':'由场景指定'):'尚未给定，首次需要时从主流推定')+'<br>推定字段可能与游戏实际状态不同。</div><h3>本轮使用的假设</h3>'+Object.values(notes).map(n=>'<p class="hint">• '+esc(n)+'</p>').join('')+'<details><summary>全部模型限制</summary>'+Object.values(info.assumptions).map(n=>'<p class="hint">• '+esc(n)+'</p>').join('')+'</details><h3>本机接口</h3><pre>GET /api/v1/demo\nGET /api/v1/catalog\nPOST /api/v1/apply\nPOST /api/v1/inspect\nPOST /api/v1/pair\nPOST /api/v1/step\nPOST /api/v1/run\nPOST /api/v1/batch</pre><p class="hint">可在 sim/README.md 查阅参数、调用示例与验证命令。场景仅在本标签页内存中，刷新前请导出。</p></section></div>';
}
function showCat(id){
 const c=byId(id);
 const edit=structuredClone(c);
 delete edit.id;delete edit.room;delete edit.away;delete edit.pending;
 modal.innerHTML='<div class="stack"><div class="split"><div class="cat">'+avatar(id)+'<h2>'+esc(c.name)+'　#'+id+'</h2></div><button data-act="close">关闭</button></div><div class="row"><label>房间 <select id="location">'+roomOptions(c.room)+'</select></label><button class="primary" data-savecat="'+id+'">应用编辑</button></div>'+condition(c)+'<p class="hint">底值 stats 依次为力量、敏捷、体质、智力、速度、魅力、幸运。疾病和技能名称使用大写英文 ID。</p><textarea id="catjson" style="height:260px" spellcheck="false">'+esc(pretty(edit))+'</textarea><div class="row">'+(c.pending?'<button class="primary" data-guest="accept" data-id="'+id+'">接纳到所选房间</button><button data-guest="dismiss" data-id="'+id+'">送走</button>':c.away?'<button data-return="'+id+'">安排今晚回家</button>':'<button data-trip="'+id+'">安排出征与回家</button><button data-frank="'+id+'">安排送给 Frank</button>')+'</div><p class="hint">出征跳过实战。回家时默认退休。实验赋予当前'+(s.options.grant_on_return?'开启':'关闭')+'。</p></div>';
 modal.showModal();
}
function download(obj,name){
 const blob=new Blob([pretty(obj)],{type:'application/json'});
 const a=document.createElement('a');a.href=URL.createObjectURL(blob);a.download='MewKit-'+name+'-D'+s.day+'.json';a.click();setTimeout(()=>URL.revokeObjectURL(a.href),500);
}
async function render(){
 $('#date').textContent='D'+s.day;$('#date').title=ins.date.month+' 月 '+ins.date.day+' 日 · '+({spring:'春',summer:'夏',fall:'秋',winter:'冬'})[ins.date.season];$('#title').textContent=tabs[tab];
 $('#nav').innerHTML=Object.entries(tabs).map(([k,v])=>'<button class="'+(k===tab?'active':'')+'" data-tab="'+k+'">'+icon(k)+v+'</button>').join('');
 if(!(room in s.rooms))room=Object.keys(s.rooms)[0];
 page.innerHTML=({overview,shops,quests,blueprint:houseView.panel,rooms:furniture,cats:roster,visitors:visitorsPanel,history:record,batch:experiments,settings})[tab]();
 if(tab==='blueprint')await houseView.start();
 if(tab==='overview')bindRetention();
 if(tab==='rooms'){fillItems();await showLayout()}
 await report();
}
async function commit(copy,reset=false){
 const next=await api('inspect',{state:copy});s=copy;ins=next;results=null;
 if(reset){history=[];sel=0;notes={};duo=[];tab='overview'}
 if(modal.open)modal.close();await render();
}
async function edit(fn){const copy=structuredClone(s);fn(copy);await commit(copy)}
async function applyCommands(...actions){
 const result=await api('apply',{state:s,actions});await commit(result.state);return result;
}
async function simulate(b){
 lastN=Number($('#duration').value);b.disabled=true;b.textContent='推演中…';
 try{
 const out=await api('run',{state:s,nights:lastN,snapshots:true});
 for(const n of out.nights)history.push({...n,labels:out.assumptions});
 sel=history.length-1;notes=out.assumptions;
 await commit(out.state);toast('已完成 '+lastN+' 晚，当前第 '+s.day+' 天');
 }finally{b.disabled=false;b.textContent='开始推演'}
}
const handlers={
 close:()=>modal.close(),
 load:()=>$('#file').click(),export:()=>download(s,'state'),
 reset:async()=>{if(confirm('恢复初始演示场景并清空本页记录？'))await commit(await api('demo'),true)},
 run:simulate,log:()=>download(history[sel],'night'),results:()=>download(results,'batch'),
 restore:async()=>{const raw=history[sel].after;if(!raw)throw Error('当前记录没有快照');notes=history[sel].labels||{};history=history.slice(0,sel+1);tab='overview';await commit(structuredClone(raw))},
 newcat:async()=>{const name=prompt('实验猫名称','实验猫 '+(s.last_id+1));if(!name)return;
 const c=(await api('demo')).cats[0];await edit(x=>{c.id=++x.last_id;c.name=name;c.room=room;c.parts={};x.cats.push(c);x.pedigree[c.id]=[]});showCat(c.id)},
 clean:()=>applyCommands({op:'clean',room}),
 arrange:()=>applyCommands({op:'arrange',room,anchors:JSON.parse($('#anchors').value)}),
 walk:async()=>{
 const out=await applyCommands({op:'walk',id:Number($('#walker').value),cell:$('#destination').value.split(',').map(Number)});
 toast(out.events.find(x=>x.type==='walk').blocked?'房间效果阻止了这次走动':'已更新停留位置');
 },
 place:()=>applyCommands({op:'place',room,item:$('#item').value,rare:$('#itemRare').checked}),
 supply:()=>{const item=$('#item').value,rare=$('#itemRare').checked;return applyCommands({op:'supply',[rare?'rare_items':'items']:{[item]:1}},{op:'place',room,item,rare})},
 upgrade:async()=>{const a={op:'upgrade',key:$('#upgrade').value};const result=await api('apply',{state:s,actions:[a]});await commit(result.state);toast('房屋已更新')},
 settings:async()=>{let copy=structuredClone(s);copy.food=Number($('#food').value);copy.base_storage=Number($('#capacity').value);
 copy.min_strays_tomorrow=Number($("#minimum").value);
 for(const el of document.querySelectorAll('.settings input'))(['auto_admit','morning_prefix','mercy_allowed'].includes(el.id)?copy:copy.options)[el.id]=el.id==='visitors'?(el.checked?'model':'off'):el.checked;
 const seeds={};
 for(const [key,field] of [['seed','#reseed'],['aux_seed','#auxSeed']]){
  const input=$(field);
  if(!input.validity.valid||input.value!==''&&!Number.isSafeInteger(Number(input.value)))throw Error('种子须为安全整数，更长的种子请用命令行传入');
  if(input.value!=='')seeds[key]=Number(input.value);
 }
 if(Object.keys(seeds).length)copy=(await api('apply',{state:copy,actions:[],...seeds})).state;
 await commit(copy);toast('设置已应用')},
 study:runStudy,
 schedule:()=>edit(x=>{x.actions=JSON.parse($('#schedule').value)}),
 raw:async()=>commit(JSON.parse($('#raw').value),true),
 batch:async b=>{const count=Number($('#count').value),start=Number($('#seed').value),n=Number($('#many').value);
 if(!Number.isSafeInteger(start)||!Number.isSafeInteger(start+count-1))throw Error('批跑种子须为安全整数');
 if(!Number.isInteger(count)||count<1||count>512)throw Error('组数应在 1 至 512 之间');
 b.disabled=true;b.textContent='计算中…';
 try{results=await api('batch',{state:s,stream:$('#stream').value,seeds:Array.from({length:count},(_,i)=>start+i),nights:n});results.duration=n;await render()}finally{b.disabled=false;b.textContent='运行实验'}}
};
document.addEventListener('click',evt=>{
 const b=evt.target.closest('button,tr[data-cat]');if(!b)return;
 lock(async()=>{
 const d=b.dataset;
 if(d.tab){tab=d.tab;await render();window.scrollTo(0,0)}
 else if(d.act==='openShops'){await edit(x=>{x.shops={jack:[],tracy:[],specials:[]}})}
 else if(d.recovery)await recoveryAction(d);
 else if(d.locker)await transferGear(d.locker);
 else if(d.depositmission||d.mission||d.trash||d.donate||d.claimnpc||d.talk||d.counter)await questAction(d);
 else if(d.visitor)await visitorAction(d);
 else if(d.finishdialog||d.dismissnote)await storyAction(d);
 else if(d.jobclaim)await claimJob(d.jobclaim);
 else if(d.buy){const out=await api('apply',{state:s,actions:[{op:'buy',shop:d.buy,index:Number(d.index)}]});await commit(out.state);const c=out.events.find(e=>e.type==='collar_buy');toast((c?'项圈 · '+jobName(c.job):'已购入')+'，剩余 '+s.coins+' 金币')}
 else if(d.room){room=d.room;duo=[];await render()}
 else if(d.cat)showCat(Number(d.cat));
 else if(d.clearbody)await applyCommands({op:"clear_remains",id:Number(d.clearbody)});
 else if(d.equip||d.takeoff){
   const id=Number(d.equip||d.id);
   if($('#catjson').value!==$('#catjson').defaultValue||$('#location').value!==byId(id).room)throw Error('请先应用猫咪编辑，再更换装备');
   const action=d.equip?{op:'equip',id,index:Number($('#gearPick').value)}:{op:'unequip',id,slot:d.takeoff};
   const out=await api('apply',{state:s,actions:[action]});
   await commit(out.state);showCat(id);
 }
 else if(d.savecat){const id=Number(d.savecat),json=JSON.parse($('#catjson').value),dest=$('#location').value;
 await edit(x=>{const c=x.cats.find(c=>c.id===id);Object.assign(c,json,{id,room:dest,away:byId(id).away});if(dest!==byId(id).room){delete c.cell;delete c.facing}})}
 else if(d.guest){const out=await api('apply',{state:s,actions:[{op:d.guest,id:Number(d.id),room:$('#location').value}]});await commit(out.state)}
 else if(d.trip||d.return)trip(Number(d.trip||d.return),!!d.return);
 else if(d.addgift)addGift();
 else if(d.plan||d.preview)await scheduleTrip(Number(d.plan||d.preview),!!d.plan);
 else if(d.frank){const id=Number(d.frank);if(!byId(id).retired)throw Error('Frank 只接受退休成猫');await edit(x=>x.actions.push({day:x.day,op:'give',npc:'Frank',id}));toast('已安排赠送')}
 else if(d.store!==undefined)await applyCommands({op:'store',room,item:s.rooms[room].items[Number(d.store)],index:Number(d.store)});
 else if(d.act)await handlers[d.act](b);
 });
});
document.addEventListener('input',e=>{if(e.target.id==='filter')fillItems();if(e.target.id==='studySpec')$('#studyResult').textContent=''});
document.addEventListener('change',e=>lock(async()=>{
 const el=e.target;
 if(el.id==='guestTemplate')$('#templateFacts').innerHTML=guestFacts(el.value);
 if(el.dataset.duo!==undefined){const i=Number(el.dataset.duo),v=Number(el.value);if(v===duo[1-i])duo[1-i]=duo[i];duo[i]=v;await render()}
 if(el.id==='item'||el.id==='itemRare')itemInfo();
 if(el.id==='night'){sel=Number(el.value);await render()}
 if(el.id==='phase')for(const d of document.querySelectorAll('.event'))d.hidden=!!el.value&&d.dataset.type!==el.value;
 if(el.id==='file'&&el.files.length){const file=el.files[0];el.value='';if(file.size>4194304)throw Error('场景过大');const raw=JSON.parse(await file.text());await commit(raw.state||raw,true);toast('已加载场景')}
}));
document.addEventListener('DOMContentLoaded',()=>lock(async()=>{const [db,init,meta]=await Promise.all([api('catalog'),api('demo'),api('info')]);data=db;info=meta;
 if(meta.version){
  $('#modelVersion').textContent='家园推演 '+meta.version;
  document.title='MewKit · 家园推演 '+meta.version;
 }
 await commit(init,true);
 if(location.hash==='#blueprint'){tab='blueprint';await render()}
}));
