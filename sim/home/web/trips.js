'use strict';
// Departure and return are state inputs. Preview never advances either random stream.
function trip(id,away){
 const cat=byId(id);
 if($('#catjson').value!==$('#catjson').defaultValue)throw Error('请先应用猫咪编辑，再安排出征');
 const roomId=$('#location').value;
 const enabled=s.options.grant_on_return;
 const controls=enabled?`
  <section class="stack">
    <h3>回家前实验赋予</h3>
    <div class="row"><select id="giftType" aria-label="赋予类别">
      <option value="active">主动技能</option><option value="passive">被动技能</option>
      <option value="diseases">疾病</option><option value="mutation">变异</option><option value="defect">缺陷</option>
    </select><select id="giftSlot" aria-label="部位"></select><select id="giftLevel" aria-label="被动等级"><option value="1">一级</option><option value="2">二级</option></select></div>
    <div class="row"><input list="giftChoices" id="giftChoice" placeholder="搜索 ID 或部位编号" aria-label="赋予内容"><datalist id="giftChoices"></datalist><button data-addgift="1">追加</button></div>
    <label class="field">实验内容 JSON<textarea id="gift" spellcheck="false">{}</textarea></label>
  </section>`:'<p class="hint">实验赋予已关闭，可在模拟设置中开启。仍可录入实际观测。</p>';
 modal.innerHTML=`<div class="stack" id="tripForm">
 <div class="split"><h2>${esc(cat.name)} · 返家计划</h2><button data-act="close">关闭</button></div>
 <div class="row"><label>回家日号 <input type="number" min="${s.day}" id="returnDay" value="${s.day+(away?0:1)}"></label>
 <label>返回房间 <select id="returnRoom">${roomOptions(roomId)}</select></label></div>
 <p class="hint">${away?'已出征':'第 '+s.day+' 天离家'}，普通成功按幼龄和队别判断退休，单独观测返家默认退休。观测按字段替换。只改个别部位请用下方增量。</p>
 <p>主动 ${esc(cat.active.join('、')||'无')}　被动 ${esc(cat.passive.join('、')||'无')}　疾病 ${esc(cat.diseases.join('、')||'无')}</p>
 <label class="row"><input id="journeyEnabled" type="checkbox">记录主猫本次到达的幕、章节和难度</label>
 <div class="row"><label>幕 <input id="journeyAct" type="number" min="0" max="127" value="1"></label>
 <label>章节 <input id="journeyChapter" type="number" min="0" max="127" value="1"></label>
 <label>难度 <input id="journeyDifficulty" type="number" min="0" max="127" value="0"></label></div>
 <p class="hint">当前最高记录 ${(cat.best_run||[0,0,0]).join(' / ')}。只在幕更高或同幕章节更高时更新，用于布奇交猫。未勾选则保持。</p>
 <div class="row"><label>结算队别 <select id="teamRole"><option value="primary">主队</option><option value="reserve">后备队</option></select></label>
 <label>出征等级 <input id="tripLevel" type="number" min="0" placeholder="沿用 ${cat.expedition_level||0}"></label></div>
 <p class="hint">整队成功时，主队的成年猫退休。后备队只在出征等级大于 0 时按年龄判定退休，装备跳过劣化。以结算时的队别为准。</p>
 <label class="field">观测结果 JSON<textarea id="actual" spellcheck="false">{}</textarea></label>
 <details><summary>部位增量、同队猫与带回物资</summary>
 <p class="hint">部位增量示例 {"head":759}。同队示例 [{"id":3,"observed":{"retired":false}},{"id":4,"lost":true}]。后备成员可写 {"id":2,"reserve":true,"observed":{"expedition_level":1}}。失联者离开名单，保留谱系。</p>
 <label class="field">部位增量<textarea id="partsDelta">{}</textarea></label>
 <label class="field">同队其他成员<textarea id="teammates">[]</textarea></label>
 <label class="field">整队物资 · food、coins、items、rare_items、backpack、random_furniture<textarea id="loot">{}</textarea></label>
 <label>累计成功次数（绝对值） <input type="number" min="${s.adventures}" id="adventures" placeholder="当前 ${s.adventures}，成功自动 +1"></label></details>
 ${tripChapters()}
 <label class="field">整队结算时的最终章节<input id="finalChapter" type="number" min="0" max="127" placeholder="默认取本次履历的最高章节，无记录按 0"></label>
 <p class="hint">成功返家会结算随身装备与背包。用上方整队物资指定完整背包，例如 {"backpack":["MoneyBag_Small",{"name":"Helmet","status":3}],"random_furniture":1}。省略背包时沿用当前背包。状态 3 在第 4 章起必变为 5，此前通常有一半概率。</p>
 ${recoveryInputs()}
 ${controls}
 <div class="row"><button data-preview="${id}">预览返家变化</button><button class="primary" data-plan="${id}">加入行动表</button></div>
 <div id="tripPreview" class="stack" aria-live="polite"></div></div>`;
 if(enabled){
   $('#giftSlot').innerHTML=opts(data.slots.map(k=>[k,k]),'head');
   $('#giftType').onchange=$('#giftSlot').onchange=giftChoices;
   giftChoices();
 }
 $('#tripForm').oninput=()=>{$('#tripPreview').innerHTML='';modal.querySelector('.notice')?.remove()};
 modal.scrollTop=0;
}
function giftChoices(){
 const type=$('#giftType').value,part=['mutation','defect'].includes(type);
 $('#giftSlot').hidden=!part;
 $('#giftLevel').hidden=type!=='passive';
 const key=$('#giftSlot').value.replace(/[1-4]$/,'');
 const list=part?Object.entries(data.parts[key]).filter(([,tags])=>tags.includes('birth_defect')===(type==='defect')).map(([i])=>i):
   type==='diseases'?data.grant_diseases:data.skills[type==='active'?'A/':'P/'];
 $('#giftChoice').value='';
 $('#giftChoices').innerHTML=opts(list.map(k=>[k,k]));
}
function addGift(){
 const type=$('#giftType').value,gift=JSON.parse($('#gift').value);
 const v=$('#giftChoice').value.trim().toUpperCase();
 if(!Array.from($('#giftChoices').options).some(o=>o.value===v))throw Error('请选择目录中的编号或名称');
 if(['mutation','defect'].includes(type)){
   const slot=$('#giftSlot').value;
   if(gift.mutation?.[slot]!==undefined||gift.defect?.[slot]!==undefined)throw Error('此部位已经指定');
   (gift[type]??={})[slot]=Number(v);
 }else{
   (gift[type]??=[]).push(v);
   if(type==='passive')(gift.levels??={})[v]=Number($('#giftLevel').value);
 }
 $('#gift').value=pretty(gift);
 $('#giftChoice').value='';
 $('#tripPreview').innerHTML='';
}
function cargoPreview(events){
 if(!events.length)return '';
 const destinations={recovery_pool:'进入回收抽选',observed_loss:'采用已填遗失清单',departed:'随离队猫移出',storage:'普通仓库',quest:'任务仓库',equipped:'保留穿戴',excluded:'未入库',supply:'满仓暂存'};
 return '<section id="cargoPreview" class="stack"><h3>装备与背包结算</h3>'+events.map(e=>{
  const name=e.item==='adventure'?'整队奖励':missionName(e.item);
  if(e.type==='cargo_wear'){
   const fields=[['status','状态'],['aux','附加值'],['str_aux','附加内容'],['durability','耐久'],['item_flags','标志']];
   const diff=fields.filter(([k])=>e.before[k]!==e.after[k]).map(([k,label])=>label+' '+(e.before[k]||'0')+' → '+(e.after[k]||'0'));
   return '<div>'+esc((e.id?'猫 #'+e.id:'背包 #'+e.index)+' · '+name+'　'+(diff.join('，')||'未变'))+'</div>';
  }
  const target=e.destination==='coins'?'金币 +'+e.amount:e.destination==='furniture'?
   (e.rare?'稀有家具':'家具')+' · '+e.furniture:destinations[e.destination]+(e.index==null?'':' #'+e.index);
  return '<div>'+esc(name+' → '+target)+'</div>';
 }).join('')+'<small>按当前种子和物品顺序预览。实际返家前若经过其他随机事件，抽取结果可能改变。</small></section>';
}
async function scheduleTrip(id,save){
 const day=Number($('#returnDay').value);
 if(!Number.isInteger(day)||day<s.day)throw Error('回家日期无效');
 const main={id,room:$('#returnRoom').value,observed:JSON.parse($('#actual').value),parts_delta:JSON.parse($('#partsDelta').value)};
 if($('#teamRole').value==='reserve')main.reserve=true;
 if($('#tripLevel').value!==''){
  if(!main.observed||Array.isArray(main.observed)||typeof main.observed!=='object')throw Error('观测结果应为对象');
  if('expedition_level' in main.observed)throw Error('请只在一个位置填写出征等级');
  main.observed.expedition_level=Number($('#tripLevel').value);
 }
 if($('#journeyEnabled').checked)main.journey=['Act','Chapter','Difficulty'].map(k=>Number($('#journey'+k).value));
 if($('#gift'))main.grant=JSON.parse($('#gift').value);
 const others=JSON.parse($('#teammates').value),loot=JSON.parse($('#loot').value);
 if(!Array.isArray(others))throw Error('同队成员应为数组');
 const body={state:s,day,members:[main,...others]};
 if(!loot||Array.isArray(loot)||typeof loot!=='object')throw Error('物资应为对象');
 if(Object.keys(loot).length)body.loot=loot;
 if($('#adventures').value!=='')body.adventures=Number($('#adventures').value);
 body.victory=$('#tripVictory').checked;
 addFailure(body,main);
 if($('#finalChapter').value!=='')body.final_chapter=Number($('#finalChapter').value);
 body.chapters=Array.from(modal.querySelectorAll('input[name=tripChapter]:checked'),el=>el.value);
 const out=await api('trip',body);
 if(save){await commit(out.state);toast('已安排 '+body.members.length+' 只猫，可在模拟设置中查看');return}
 $('#tripPreview').innerHTML='<p class="hint">按当前状态预览七维和解锁条件。中途可能提前解锁，实际以返家日为准。未推进时间或写入行动表。</p>'+
 (out.casualties==null?'':'<div class="chip" id="tripLossCount">本次计入损失 '+out.casualties+' 只</div>')+
 out.unlock_events.map(e=>'<div>通关解锁 · '+esc(storyTitle(e.task))+'</div>').join('')+
 out.mission_events.map(e=>'<div class="chip">任务装备达标 · #'+e.id+' · '+esc(missionName(e.item))+' · '+esc(chapterNames[e.chapter]||e.chapter)+'</div>').join('')+
 cargoPreview(out.cargo_events)+
 recoveryPreview(out.recovery_events)+
 out.class_events.map(e=>'<div>'+esc(jobName(e.job))+(e.queued?' · 返家后可解锁':' · 已解锁或已待领取')+'</div>').join('')+
 out.preview.map(row=>'<section><h3>#'+row.id+'　'+esc(byId(row.id).name)+'</h3><p>'+(row.reserve?'后备队 · ':'')+(row.lost?({fled:'提前逃离',temporary:'临时离队未归',fled_final:'收尾时逃离',dead_final:'收尾时死亡'}[row.exit]||'未归队'):(row.retired?'退休':'未退休')+' · '+row.before.join(' ')+' → '+row.after.join(' '))+'</p>'+
 (row.lost?'':'<details><summary>字段变化</summary><pre>'+esc(pretty(row.changes))+'</pre></details>')+'</section>').join('');
 $('#tripPreview').scrollIntoView({block:'nearest'});
}
