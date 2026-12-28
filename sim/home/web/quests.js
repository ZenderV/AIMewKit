'use strict';
const archiveNames={basestats:'基础属性',inbreeding:'近交系数',sexuality:'性取向',tags:'标签',aggression:'攻击性',relationships:'关系'};
const taskTitle={beanies_quests_intro:'首次委托',beanies_quests_repeat:'重复委托',tink_prettybow:'汀可的蝴蝶结',tink_max_intro:'首次金币奖励',tink_max_repeating:'常规金币奖励',tink_max_repeating_quick:'快速金币奖励',jack_max_intro:'首次稀有加成',jack_max_repeating:'重复稀有加成'};
function questTitle(name){
 if(name.startsWith('upgrade_storage_')){
  const id=name.slice(16);
  return '仓库扩建 · '+({repeating_intro:'首次加格',repeating_normal:'普通',repeating_hard:'困难',repeating_crazy:'疯狂',repeating_impossible:'极限'}[id]||id);
 }
 if(name.startsWith('jack_shopupgrade'))return '家具店升级 · '+name.slice(-1);
 return taskTitle[name]||'档案 · '+archiveNames[name.slice(5)];
}
function rewardName(rule,npc){
 if(npc==="Beanies")return rule.generate_beanies_quest==='intro'?'说服装置':'抽取一件任务道具';
 if(npc==="OrganGrinder")return rule.shop_level_up?"回收等级 +1":"疾病针剂 × 1";
 if(npc==='Butch')return rule.storage_expansion?'仓库边长 +1':'仓库 +1 格（上限 400）';
 if(rule.coins)return rule.coins+' 金币';
 if(rule.gift_item)return rule.gift_item+' × 1';
 if(rule.set_savefile_flag)return '解锁'+archiveNames[rule.set_savefile_flag.slice(15)];
 return rule.shop_level_up?'家具店等级 +1':'稀有奖励计数 +1';
}
const contacts={Tink:'汀可',Jack:'杰克',Frank:'弗兰克',Tracy:'特蕾茜',Butch:'布奇',Beanies:'比尼斯博士'};
function questControls(npc,rec){
 const name=contacts[npc],list=rec.eligible.map(id=>[id,byId(id).name+' · #'+id]);
 const criteria={Beanies:'有变异部位、疾病或寄生装备',Butch:'已退休，幕 / 章节 / 难度分别 ≥ '+(rec.minimum||[]).join(' / '),Tink:'日龄 ≤ 1 或永久幼龄',Jack:'伤病层数大于零',Frank:'已退休',Tracy:'日龄 ≥ '+(rec.age??'任务门槛')};
 const quest=!!data.quests[npc];
 const select=`<div class="row"><select aria-label="送给${name}" id="member${npc}">${opts([['','选择符合条件的成员'],...list],'')}</select>
 ${quest?`<label><input id="auto${npc}" type="checkbox" checked> 自动领奖</label>`:''}<button data-donate="${npc}">交给${name}</button></div>`;
 let input=list.length?select:'<p class="hint">当前没有符合条件的成员</p>';
 if(!rec.unlocked)input='<p class="hint">'+(npc==='Jack'?'留一件家具在库存，推演一晚后查看。':'尚未解锁')+'</p>';
 else if(!rec.accepting&&npc==='Beanies')input='<a href="#story">到下方章节与家园对话中完成收猫对话</a>';
 else if(!rec.accepting)input=`<button data-counter="${npc}">模拟完成${name}的接收对话</button>`;
 else if(rec.ready&&quest)input=`<button class="primary" data-claimnpc="${npc}">领取奖励</button>`;
 else if(rec.blocked)input='<p class="hint">'+esc(rec.blocked)+'</p>';
 const reject=Object.entries(rec.reasons).map(([id,reason])=>'<div class="split"><span>'+esc(byId(id).name)+' · #'+id+'</span><small>'+esc(reason)+'</small></div>');
 return `<div class="hint">${criteria[npc]}　·　符合条件 ${list.length} 只</div>${input}
 ${reject.length?'<details><summary>未入选原因 · '+reject.length+'</summary>'+reject.join('')+'</details>':''}`;
}
const houseBonus={SmallHouse_Attic:'阁楼',MediumHouse:'中型房屋',MediumHouse_SmallRoom:'一楼小房',LargeHouse:'大型房屋',LargeHouse_Floor2Large:'二楼大房',LargeHouse_Floor2Small:'二楼小房'};
const shopBonus={blankcollar:'空白项圈',special_foodbox:'储粮箱',bonus_rare_item:'稀有物品',random_unique_idol:'未解锁的随机神像'};
function missionName(k){
 const label=data.equipment[k]?.label;
 return label?label+' · '+k:k;
}
function missionState(v){
 if(v.ready)return `<button class="primary" data-mission="${esc(v.item)}" data-auto="1">${v.completed?'交还并领奖':'确认遗失并结束任务'}</button>`;
 const where=v.locations[0];
 if(v.locations.length>1)return '<small>存在多份实例，请核对场景</small>';
 if(v.away)return '<small>出征中，等待携带者归队</small>';
 if(v.completed&&['equipped','supply','backpack'].includes(where))
   return `<button data-depositmission="${esc(v.item)}">已达标，放回任务栏</button>`;
 if(where==='trash')return '<small>道具在弃置栏，仍算持有，可在仓库取回。过夜时清空弃置栏。</small>';
 if(v.completed)return '<small>已达标，需先核对目的地或领取排在前面的任务。</small>';
 return '<small>'+(where==='equipped'?'携带者 #'+v.carrier+' 通关目标章节后达标。':where?'取出并穿戴后，在返家计划中登记对应通关章节。':'待核销，请先处理排在前面的任务。')+'</small>';
}
function missions(){
 const info=ins.sidequests,regions=data.beanies.destinations,place={trash:'弃置栏',supply:'临时补给',quest:'任务仓库',equipped:'已装备',backpack:'背包'};
 const label=k=>(chapterNames[k]||k)+' · '+regions[k]+' 金币';
 const options=Object.keys(regions).map(k=>[k,label(k)]);
 const list=info.active.map(v=>`<div class="stack">
 <b>${esc(missionName(v.item))} · ${v.locations.map(k=>place[k]).join('、')||'未找到道具'}</b>
 ${v.chapter?esc(label(v.chapter)):'<select aria-label="归档任务目的地" id="dest'+esc(v.item)+'">'+opts([['','补录任务目的地'],...options],'')+'</select>'}
 <small>完成奖励　${esc(missionName(v.reward))}</small>
 ${missionState(v)}
 <details><summary>补录实况，覆盖推演结果</summary>
 <p class="hint">仅在实战信息与当前模拟不同或旧档缺少标记时使用。</p>
 <div class="row"><button data-mission="${esc(v.item)}" data-success="1" ${v.locations.length===1&&!v.away?'':'disabled'}>实况已完成并交还</button>
 <button data-mission="${esc(v.item)}" data-success="0" ${v.away?'disabled':''}>实况已丢失</button></div></details></div>`).join('');
 return `<div class="split"><b>进行中 ${info.active.length} / 5</b><small>独立抽取 ${info.draws} 次</small></div>
 ${list}<details><summary>查看目的地和报酬</summary>
 <p class="hint">通关且满足前置条件的地点等概率入选。没有候选时使用山洞。默认按归队成员携带的道具判断。途中换装需补录，抽取顺序仍缺归档正例。</p>
 ${options.map(([k,t])=>'<div class="split"><span>'+esc(t)+'</span><small>'+(info.possible.includes(k)?'可选':!info.possible.length&&k==='caves'?'保底':'未满足')+'</small></div>').join('')}</details>`;
}
function questCard(npc){
 const name=contacts[npc],table=data.quests[npc],rec=ins.gifts[npc];
 const keys=table?Object.keys(table):[],rule=table?.[rec.task],index=keys.indexOf(rec.task);
 const stage=rule?'阶段 '+(index+1)+' / '+keys.length:npc==='Frank'?'扩建':'补给店';
 const title=rule?questTitle(rec.task):npc==='Frank'?'房屋扩建':'商店解锁';
 const bonus=rule?rewardName(rule,npc):npc==='Frank'?(rec.upgrades||[]).map(x=>houseBonus[x]||x).join('、'):shopBonus[rec.reward]||rec.reward;
 return `<article class="card stack quest">
 <div class="split"><h2>${name}</h2><span class="chip">${stage}</span></div>
 ${rec.task?`<div class="split"><b>${title}</b><strong>${rec.favor} / ${rec.target}</strong></div>
 <progress value="${rec.favor}" max="${rec.target}"></progress>
 <div>奖励　${esc(bonus)}${rule?.repeat>1?'　·　本阶段已领 '+(s.quests?.[npc]?.repeats||0)+' / '+rule.repeat+' 次':rule?.repeat===null?'　·　可重复':''}</div>`:''}
 ${questControls(npc,rec)}
 ${npc==="Beanies"?missions():""}
 ${rule?`<details><summary>全部任务和对话抽数</summary>${keys.map((k,i)=>`<div class="split"><span>${i===index?'● ':''}${questTitle(k)} · ${table[k].favor} 只${npc==='Butch'?' · '+[table[k].required_act,table[k].required_chapter,table[k].required_difficulty||0].join('/') : ''}</span><small>${rewardName(table[k],npc)} · 抽取 ${table[k].dialogs?1:0} 次</small></div>`).join('')}</details>`:''}
 </article>`;
}
function jackPanel(){
 const t=s.jack_tutorial||{},n=t.through,unknown=n===null;
 const status=!t.available?'尚未解锁':!t.registered?'可登记':unknown?'已登记 · 领取未知':'已登记 · 第 '+n+' / 8 段';
 const choices=unknown?'<button data-talk="4">假设今天领取</button><button data-talk="4" data-received="1">标为过去已领</button>':
 n<4?'<button data-talk="4">推进至赠礼</button>':n<7?'<button data-talk="7">推进至家具提示</button>':n<8?'<button data-talk="8">模拟打开家具界面并完成</button>':'';
 return `<section class="card stack"><div class="split"><h2>杰克的家具教程</h2><span class="chip">${status}</span></div>
 <p class="hint">登记不触发抽奖。第 4 段结束时随机获得一件垃圾桶家具，第 7 段等待打开家具界面。
 ${unknown?'旧档缺少对话位置。选择过去已领只标记状态，保留当前库存和随机游标。':s.jack_gift_claimed?'本场景已领取。':'对话由你推进。'}</p>
 ${t.available&&choices?'<div class="row">'+choices+'</div>':''}</section>`;
}
function stevenPanel(){
 const rec=s.quests?.Steven,task=rec?.task||'steven_milliontrashed';
 const target=data.quests.Steven[task].favor,favor=rec?.favor||0;
 const choices=[['','选择要移出的模拟成员'],...residents().map(c=>[c.id,c.name+' · #'+c.id+' · '+roomLabel(c.room)])];
 return `<section class="card stack quest">
  <div class="split"><h2>史蒂文</h2><b id="stevenCounter">${favor.toLocaleString('zh-CN')} / ${target.toLocaleString('zh-CN')}</b></div>
  <progress aria-label="史蒂文任务进度" value="${favor}" max="${target}"></progress>
  <p class="hint">从家中移出成员、手动清理遗体或家具自动移走成员时，每个对象计一次。腐化、食用遗体、谢绝访客和交给其他联系人不增加此计数。</p>
  <div class="row"><select aria-label="史蒂文移出对象" id="trashMember">${opts(choices,'')}</select>
   <button data-trash="1">移出模拟家园</button><button data-tab="cats">前往清理遗体</button>
   ${rec?.ready?'<button data-claimnpc="Steven">完成百万次任务对话</button>':''}</div>
  <p class="hint">移出只作用于当前推演，保留谱系。达到目标后可手动结算任务，奖励表未列出物品或金币。</p>
 </section>`;
}
function lockerPanel(){
 const box=s.locker||{slots:{},backpack:[]},v=ins.locker;
 const options=(list)=>opts(list.map(([i,item])=>[i,'#'+i+' · '+gearText(item)+(item.str_aux?' · '+item.str_aux:'')]));
 const loose=(s.supply_items||[]);
 return `<section class="card stack quest">
  <div class="split"><h2>装备仓库</h2><b id="lockerCount">${v.used} / ${v.capacity} 格</b></div>
  <progress aria-label="已使用仓库格数" value="${v.used}" max="${v.capacity}"></progress>
  <p class="hint">边长 ${3+v.upgrades}　·　额外 ${v.extra} 格　·　空闲 ${v.free} 格。另有 ${v.quest} 件任务装备不占格。布奇扩建装备仓库，食物另计。取出的物品进入临时补给，可在猫咪详情穿戴。</p>
  ${v.used?`<div class="row"><select aria-label="仓库装备" id="lockerSlot">${options(Object.entries(box.slots))}</select><button data-locker="withdraw">取出到补给</button><button data-locker="discard_slot">移到弃置栏</button></div>`:'<p>仓库为空</p>'}
  ${v.quest?`<div class="row"><select aria-label="任务装备" id="questIndex">${options(Object.entries(box.quest))}</select><button data-locker="withdraw_quest">取出任务装备</button><button data-locker="discard_quest">移到弃置栏</button></div>`:''}
  ${box.trash?.length?`<div class="row"><select aria-label="弃置装备" title="过夜时清空" id="trashIndex">${options(Object.entries(box.trash))}</select><button data-locker="restore_item">取回到仓库</button><small>过夜时清空弃置栏</small></div>`:''}
  ${v.backpack?`<div class="row"><select aria-label="背包装备" id="packIndex">${options(Object.entries(box.backpack))}</select><button data-locker="unpack">从背包取出</button></div>`:''}
  ${loose.length?`<div class="row"><select aria-label="可入库补给" id="storeIndex">${options(Object.entries(loose))}</select><button data-locker="stash">存入仓库</button></div>`:''}
  <div class="row"><button data-tab="cats">前往猫咪详情</button><small>按归档排序值连续编号，从 0 开始。背包取出和临时补给为模拟操作。</small></div>
 </section>`;
}
async function transferGear(op){
 const select={unpack:'packIndex',withdraw_quest:'questIndex',discard_quest:'questIndex',restore_item:'trashIndex',stash:'storeIndex'};
 const cmd={op:op.startsWith('discard_')?'discard_item':op};
 if(select[op])cmd.index=Number($('#'+select[op]).value);
 else cmd.slot=Number($('#lockerSlot').value);
 await applyCommands(cmd);
 toast(({discard_item:'已移到弃置栏，过夜前可取回',restore_item:'已取回到仓库',stash:'已存入仓库'})[cmd.op]||'已取出到临时补给');
}
function quests(){
 return `<section class="card stack"><div class="split"><h2>交猫与奖励</h2><b>${s.coins} 金币</b></div>
 <p class="hint">交猫会从模拟家园移除成员。下拉框只列出符合条件的猫。杰克接收交猫和赠送家具是两段独立对话，升级效果仍待归档验证。</p>
 <div class="row">档案已解锁　${s.catinfo_flags?.length?s.catinfo_flags.map(k=>'<span class="chip">'+esc(archiveNames[k.slice(15)]||k)+'</span>').join(''):'暂无'}</div></section>
 <div class="questGrid">${Object.keys(contacts).map(questCard).join('')}${lockerPanel()}</div>${recoveryPanel()}${stevenPanel()}${jackPanel()}${storyPanel()}`;
}
async function questAction(d){
 if(d.depositmission){
   const v=ins.sidequests.active.find(x=>x.item===d.depositmission);
   const ops=[],where=v.locations[0];
   if(where==='equipped')ops.push({op:'unequip',id:v.carrier,slot:v.slot});
   if(where==='backpack')ops.push({op:'unpack',index:v.index});
   ops.push({op:'stash',index:where==='supply'?v.index:(s.supply_items||[]).length});
   await applyCommands(...ops);
   toast('已放回任务栏');return;
 }
 if(d.mission){
   const cmd=d.auto?{op:'sidequest_claim',item:d.mission}:{op:'sidequest_result',item:d.mission,success:d.success==='1'};
   const box=$('#dest'+d.mission);
   if(cmd.success&&box)cmd.chapter=box.value;
   const out=await applyCommands(cmd);
   const e=out.events.find(v=>v.type==='sidequest_closed');
   toast(e.success?'已获得 '+e.coins+' 金币和 '+missionName(e.reward)+(e.location==='supply'?'，仓库已满，暂存补给':'，已入库'):'已登记丢失，任务结束');
   return;
 }
 if(d.trash){
   const id=Number($('#trashMember').value);
   if(!id)throw Error('请先选择要移出的成员');
   await applyCommands({op:'trash',id});
   toast('已移出，史蒂文任务计数 +1');return;
 }
 const npc=d.donate||d.claimnpc;
 let action;
 if(d.counter){
   await applyCommands({op:'begin_accepting',npc:d.counter});
   toast(contacts[d.counter]+'已开始接收猫');return;
 }
 if(d.donate){
   const id=$('#member'+npc).value;
   if(!id)throw Error(npc==='OrganGrinder'?'请先选择遗体':'请先选择要交出的成员');
   action={op:'give',npc,id:Number(id),claim:$('#auto'+npc)?.checked??true};
 }else if(d.claimnpc)action={op:'claim_task',npc};
 else{
   action={op:'jack_dialog',through:Number(d.talk),opened:d.talk==='8'};
   if(s.jack_tutorial.through===null)action.previously_claimed=!!d.received;
 }
 const out=await applyCommands(action);
 const item=out.events.find(e=>e.type==='tutorial_gift'),reward=out.events.find(e=>e.type==='quest_reward');
 toast(npc==='Steven'?'史蒂文任务计数已重置':item?'收到家具 · '+item.item:reward?'已领取 · '+rewardName(reward.reward,npc):npc==='OrganGrinder'?'已交付遗体':npc?'已交出成员，进度已更新':'对话进度已更新');
}
