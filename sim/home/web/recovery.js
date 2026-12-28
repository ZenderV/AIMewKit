'use strict';

function recoveryText(row){
 if(row.kind==='coins')return row.amount+' 金币';
 if(row.kind==='food')return row.amount+' 食物';
 return gearText(row)+(row.str_aux?' · '+row.str_aux:'');
}
function recoveryInputs(){
 return `<details id="lossInputs"><summary>出征失败与遗失物资</summary>
 <div class="stack"><p class="hint">按劣化后、回收前的整队遗失清单录入，留空时用当前背包模拟劣化，家中原有资源保持不变。回收物要在 NPC 任务中领取。成功与失败只能选一项。</p>
 <div class="row"><label><input type="checkbox" id="tripFailure"> 登记普通冒险失败</label>
 <label><input type="checkbox" id="mainLost"> 主猫未归队</label></div>
 <label class="field">主猫未归队原因<select id="mainExit">
 <option value="">原因不明</option><option value="fled">提前逃离，收尾前已离队</option>
 <option value="temporary">临时离队，收尾仍未归队</option>
 <option value="fled_final">收尾时逃离，仍在队列</option><option value="dead_final">收尾时死亡，仍在队列</option></select></label>
 <p class="hint">选择具体原因会自动登记未归队。逃离和临时离队未归不计入损失。普通失败时，仍在队列的逃离者会卸下可移动装备，参与回收。已填遗失清单时只按清单抽选。</p>
 <div class="row"><label>遗失金币 <input type="number" id="lostCoins" min="0" value="0"></label>
 <label>遗失食物 <input type="number" id="lostFood" min="0" value="0"></label></div>
 <label class="field">遗失装备 · 按背包顺序填写 JSON 数组<textarea id="lostItems" spellcheck="false" placeholder="留空沿用背包，[] 表示没有遗失装备"></textarea></label>
 <p class="hint">示例 ["EnergyDrink",{"name":"GnarledClaw","durability":13,"aux":1}]。任务装备和状态值为 5 的物品不参与。</p>
 <label class="field">本次损失计数 · 成功或失败时可指定<input type="number" id="casualties" min="0" placeholder="原因不明者加失败收尾死亡数"></label>
 </div></details>`;
}
function addFailure(body,main){
 const reason=$('#mainExit').value;
 if($('#mainLost').checked||reason){
  const final=reason==='dead_final'||reason==='fled_final';
  if(!main.observed||Array.isArray(main.observed)||typeof main.observed!=='object'||
     (!final&&(Object.keys(main.observed).length||main.reserve))||!main.parts_delta||Object.keys(main.parts_delta).length||main.journey||Object.keys(main.grant||{}).length)
    throw Error('未归队时请清空返家内容。仅收尾离队可指定后备队及装备观测。');
  const row=reason?{id:main.id,exit:reason}:{id:main.id,lost:true};
  if(final){row.observed=main.observed;if(main.reserve)row.reserve=true}
  body.members[0]=row;
 }
 if($('#casualties').value!=='')body.casualties=Number($('#casualties').value);
 if($('#tripFailure').checked){
  body.failure={coins:Number($('#lostCoins').value),food:Number($('#lostFood').value)};
  if($('#lostItems').value.trim())body.failure.items=JSON.parse($('#lostItems').value);
 }
}
function recoveryPreview(events){
 const result=events.find(e=>e.type==='adventure_failed');
 if(!result)return '';
 const picks=events.filter(e=>e.type==='recovery_pick');
 return `<div id="lossPreview" class="stack"><h3>预计回收 · 等级 ${result.rules.level}</h3>
 <p>${result.offers.map(x=>esc(recoveryText(x))).join('，')||(result.unlocked?'没有可回收物品':'弗兰克尚未解锁')}</p>
 ${picks.map(e=>`<p class="hint">背包索引 ${e.indices.join('、')}　选中 #${e.winner} · ${esc(e.item)}</p>`).join('')}
 <p class="hint">以当前随机状态预览。中间经过其他行动或过夜时，实际抽取结果可能变化。</p></div>`;
}
function recoveryPanel(){
 const box=s.recovery||{stock:[],needles:[],failures:0,pending_favor:0};
 const r=ins.recovery,g=ins.gifts.OrganGrinder,table=data.quests.OrganGrinder;
 const active=table[g.task];
 const wait=g.unlocked&&(!g.accepting||box.fresh);
 const bodyOptions=g.eligible.map(id=>[id,'#'+id+' · '+roomLabel(s.graveyard.find(c=>c.id===id).room)]);
 const title=(name,row)=>row.shop_level_up?'升至 '+(Object.keys(table).indexOf(name)+1)+' 级':name==='organ_max_intro'?'首次针剂':'重复针剂';
 return `<section id="recoveryPanel" class="card stack quest">
 <div class="split"><h2>出征回收处</h2><span class="chip">${g.unlocked?'等级 '+r.level+' / 7':'尚未解锁'}</span></div>
 <div class="row"><b>${(100*r.fraction).toFixed(0)}% 回收</b><span>金币保底 ${r.minimum.coins}</span><span>食物保底 ${r.minimum.food}</span><span>最多 ${r.slots} 件 · 每件抽 ${r.picks} 次</span></div>
 <p class="hint">回收量向上取整，保底受遗失量限制。${r.level===5||r.level===6?`按原版浮点精度，遗失 100 金币时回收 ${Math.ceil(r.fraction*100)} 金币。`:""}首次解锁时金币和食物各至少 1。装备按原版稀有度择优，同分保留先抽到的一件。下一次普通冒险结算会清空当前货架。</p>
 ${!g.unlocked?'<div class="row"><button data-tab="cats">前往猫咪档案</button><span>解锁弗兰克后，在返家计划中登记一次普通冒险失败。</span></div>':''}
 ${wait?`<div><button class="primary" data-recovery="visit">${!g.accepting?'完成回收处介绍':'查看本次回收并结算已达标任务'}</button></div>`:''}
 ${box.stock.map((row,i)=>`<div class="split"><span>${esc(recoveryText(row))}</span>
 ${row.sold?'已取走':`<button data-recovery="collect" data-index="${i}" ${wait||!g.accepting?'disabled':''}>${row.cost?row.cost+' 金币':'取回'}</button>`}</div>`).join('')}
 <div class="split"><h3>遗体交付 · ${title(g.task,active)}</h3><b id="organCounter">${g.favor} / ${g.target}</b></div>
 <progress aria-label="回收处任务进度" max="${g.target}" value="${g.favor}"></progress>
 <p class="hint">累计失败 ${box.failures} 次，出征损失待结算 ${box.pending_favor} 点。交付家中遗体会将其移出房间，保留谱系，史蒂文的移出计数不变。</p>
 ${!wait&&g.ready&&g.unlocked?'<div><button data-claimnpc="OrganGrinder">领取任务奖励</button></div>':''}
 ${!wait&&bodyOptions.length?`<div class="row"><select aria-label="交付遗体" id="memberOrganGrinder">${opts([['','选择家中遗体'],...bodyOptions],'')}</select>
 <label><input id="autoOrganGrinder" type="checkbox" checked> 自动领奖</label><button data-donate="OrganGrinder">交付遗体</button></div>`:''}
 ${g.unlocked&&!g.ready&&!bodyOptions.length?'<small>当前没有可交付的遗体。</small>':''}
 ${box.needles.length?'<p>已领针剂 · '+esc(box.needles.join('、'))+'（只记录内容）</p>':''}
 <details><summary>九个任务与好感要求</summary>${Object.entries(table).map(([k,v])=>`<div class="split"><span>${g.task===k?'● ':''}${title(k,v)}</span><span>${v.favor} 点</span></div>`).join('')}</details>
 </section>`;
}
async function recoveryAction(d){
 if(d.recovery==='visit')await applyCommands({op:'recovery_visit'});
 else await applyCommands({op:'recover',index:Number(d.index)});
 toast(d.recovery==='visit'?'已完成回收对话':'已取回物资');
}
