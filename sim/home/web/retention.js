'use strict';
// Conditional odds use the public endpoint. Editing this panel never edits s or advances a stream.
function retentionPanel(){
 const v=ins.population;
 const exemptRooms=Object.entries(ins.rooms).filter(([,r])=>r.effects.RemoveKittenLimit).map(([k])=>roomLabel(k));
 const label=(title,id,value,limit)=>`<label>${title}<input type="number" id="${id}" required min="0" max="${limit}" step="1" value="${value}"></label>`;
 return `<section class="card stack retention">
  <div class="split"><h2>幼猫留存试算</h2><span class="chip">${esc(s.house)} · 全屋</span></div>
  <div class="row"><span>在家 ${v.living} 只</span><span>遗体 ${v.remains} 具</span><span>出征 ${v.away} 只</span><span>待接纳 ${v.pending} 只</span></div>
  <div class="retention-grid"><div class="stack">
   <div class="retention-params">${label('全屋计数','retCount',v.total,1000000)}${label('候选幼猫','retBorn',6,1000)}${label('其中豁免','retFree',0,1000)}</div>
   <p class="hint">当前豁免房间　${esc(exemptRooms.join('、')||'无')}。豁免数指在这些房间出生的候选数，可以手填假设值。</p>
   <p class="hint">${v.override===null?'默认计入在家活猫和遗体。实际计数在家具移走成员和喂食结算后确定。':'场景已指定本晚全屋计数。'}改动只用于试算，不改变场景和随机状态。</p>
  </div><div id="retResult" class="stack" aria-live="polite">正在试算…</div></div>
 </section>`;
}

function retentionResult(r,actual=false){
 const v=r.population, t=r.limits;
 const header=actual?`<div class="split"><h2>当晚幼猫留存</h2><b>实际留 ${r.kept} / ${r.candidates} 只</b></div>
  <p>配对前　活猫 ${v.living} · 遗体 ${v.remains} · 全屋计数 ${v.total}${v.override===null?'':'（指定）'} · 豁免 ${r.exempt} 只，其中 ${r.exempt_protected} 只已占保护名额</p>`:'';
 return header+`<div class="row">
  <span class="chip">保护名额 ${r.quota}</span><span class="chip">普通幼猫留存率 ${r.ordinary_probability===null?'无':pct(r.ordinary_probability)}</span>
  <span class="chip">预计留 ${fmt(r.expected_kept)} 只</span>
 </div>
 <div class="retention-dist">${r.distribution.map(d=>`<div class="statline"><span>留 ${d.kept} 只</span><b>${pct(d.p)}</b></div><div class="bar"><i style="width:${pct(d.p)}"></i></div>`).join('')}</div>
 <p class="hint">阈值 ${t.threshold} · 超额 ${r.excess} · 每超出 ${t.step} 只降一档，最低 ${t.min_limit} 个名额 · 洗牌消耗 ${r.shuffle_draws} 次。先从全部候选中分配保护名额，未抽中的豁免幼猫仍可留下。</p>`;
}

function bindRetention(){
 const panel=$('.retention');
 if(!panel)return;
 const target=$('#retResult');
 let seq=0, timer;
 const update=async token=>{
  const inputs=[...panel.querySelectorAll('input')];
  const [census,candidates,exempt]=inputs.map(i=>i.valueAsNumber);
  if(inputs.some(i=>!i.validity.valid)||exempt>candidates){
   target.textContent='请填写非负整数。候选最多 1000 只，豁免数不能超过候选数。';return;
  }
  try{
   const result=await api('retention',{state:{...s,census},candidates,exempt});
   if(seq===token&&target.isConnected)target.innerHTML=retentionResult(result);
  }catch(e){if(seq===token)target.textContent=e.message}
 };
 panel.oninput=()=>{clearTimeout(timer);timer=setTimeout(update,120,++seq)};
 update(++seq);
}
