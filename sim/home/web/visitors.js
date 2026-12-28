'use strict';
const visitorPct=p=>p>0&&p<.001?Number((p*100).toPrecision(4))+'%':pct(p);
function visitorsPanel(){
 const a=ins.invitations,enabled=s.options.visitors==='model',waiting=s.cats.filter(c=>c.pending);
 const latest=history.at(-1)?.events.find(e=>e.type==='invitations');
 const guest=c=>'<div class="split"><div class="cat">'+avatar(c.id)+'<div><b>#'+c.id+' '+esc(c.name)+'</b><p>'+
 esc(data.visitors[c.template]?.name||'普通来猫')+' · '+(c.blocked?'禁配':'可接纳')+' · '+c.stats.join(' ')+'</p></div></div><div class="row">'+
 '<button data-cat="'+c.id+'">详情</button><button data-visitor="dismiss" data-id="'+c.id+'">谢绝</button>'+
 '<button class="primary" data-visitor="accept" data-id="'+c.id+'">接纳</button></div></div>';
 const bars=a.distribution.map((p,i)=>'<div><div class="statline"><span>'+(i+1)+' 只</span><b>'+visitorPct(p)+'</b></div><div class="bar"><i style="width:'+pct(p)+'"></i></div></div>').join('');
 const last=latest?'<div class="notice">上次结算 · D'+latest.day+'　余粮 '+latest.food+'　符合条件 '+latest.eligible+' 只　'+(latest.mercy?'触发救济':'常规')+'　来猫 '+latest.count+' 只</div>':'';
 const cases=Object.entries(data.visitors).map(([k,t])=>[k,t.name+' · '+k]);
 return (waiting.length?'<section class="card stack"><div class="split"><h2>等待接纳 · '+waiting.length+'</h2><label>安置到 <select id="guestRoom">'+roomOptions(room)+'</select></label></div><p class="hint">未接纳的访客将在下次过夜前离开。</p>'+waiting.map(guest).join('')+'</section>':'')+
 '<div class="cols"><section class="card stack"><div class="split"><h2>来猫数量 · D'+a.day+'</h2><span class="chip">'+(enabled?(a.mercy?'救济':'常规'):'未开启 · 仅预览')+'</span></div>'+
 '<p>符合条件 '+a.eligible+' 只　余粮 '+a.food+' 份　额外检定 '+a.trials+' 次'+(a.boss?'　首领日':'')+'</p>'+bars+
 '<div class="split"><b>平均来猫</b><b>'+fmt(a.expected)+' 只</b></div><p class="hint">按当前猫、余粮和房效估算。过夜后会按实际状态重算。可用成年猫少于 3 只，且剩粮低于 10 或遇到首领日时，触发救济。</p>'+last+'</section>'+
 '<section class="card stack"><h2>特殊来猫概率</h2><div class="pairbox"><div><small>至少一只特殊来猫</small><b>'+visitorPct(a.any_special)+'</b></div><div><small>指定模板至少一次</small><b>'+visitorPct(a.specific_template)+'</b></div></div>'+
 '<p>首只特殊概率 '+visitorPct(a.special)+'　'+(a.counter<0?'无首领奖励':'一次性加成 +'+(a.counter+1)+' 个百分点')+'</p>'+
 '<p class="hint">特殊模板等概率抽取。救济时仅第一只带入房效和特殊概率。</p>'+
 '<label>次晨来猫 <select id="guestMode">'+opts([['off','关闭'],['wait','手动接纳'],['auto','自动接纳']],enabled?(s.auto_admit?'auto':'wait'):'off')+'</select></label>'+
 '<label>下次至少来几只 <input id="guestMinimum" type="number" min="1" max="6" value="'+Math.min(6,Math.max(1,a.minimum))+'"></label>'+
 '<div class="row"><button class="primary" data-visitor="settings">应用设置</button><button data-tab="overview">回总览推演</button></div></section></div>'+
 '<div class="cols"><section class="card stack"><h2>特殊来猫实验 · '+cases.length+' 种</h2><label>选择模板 <select id="guestTemplate">'+opts(cases,cases[0][0])+'</select></label>'+
 '<div id="templateFacts">'+guestFacts(cases[0][0])+'</div><div class="row"><select aria-label="实验猫房间" id="templateRoom">'+roomOptions(room)+'</select><button data-visitor="generate">添加到家园</button></div>'+
 '<p class="hint">即时加入当前模拟，消耗随机数。跳过特殊概率判定和模板抽签，其余个体属性照常生成。</p></section>'+
 '<section class="card stack"><h2>首领胜利记录</h2><p class="hint">只填入已结算的胜利结果。选中的猫写入履历，下一次来猫将使用本次难度。不会模拟战斗和其他奖励。</p>'+
 '<label>首领 <select id="guestBoss">'+opts(data.house_bosses.map(k=>[k,k]),s.house_boss)+'</select></label>'+
 '<label>难度 <input type="number" id="guestDifficulty" min="-1" value="'+(s.boss_difficulty??0)+'"></label>'+
 '<details><summary>选择记入履历的猫</summary><div class="row">'+s.cats.filter(c=>!c.pending).map(c=>'<label><input type="checkbox" name="bossMember" value="'+c.id+'"> #'+c.id+' '+esc(c.name)+'</label>').join('')+'</div></details>'+
 '<div><button data-visitor="boss">记录胜利</button></div></section></div>';
}
function guestFacts(k){
 const t=data.visitors[k];
 return '<div class="row"><span class="chip">'+(t.gender==='any'?'沿用初始性别':'雄性')+'</span><span class="chip">'+(t.no_breed==='true'?'禁配':'未禁配')+'</span></div>'+
 '<p>声音编号 '+esc(t.voice)+' · 音高 ×'+t.pitch+' · 配色 '+t.parts.palette+'</p><details><summary>遗传部位编号</summary><pre>'+esc(pretty(t.parts))+'</pre></details>';
}
async function visitorAction(d){
 if(d.visitor==='settings'){
    const mode=$('#guestMode').value,minimum=$('#guestMinimum');
    if(!minimum.value||!minimum.reportValidity())return;
    await edit(x=>{x.options.visitors=mode==='off'?'off':'model';x.auto_admit=mode==='auto';x.min_strays_tomorrow=Number(minimum.value)});
    toast('来猫设置已应用');
 }else if(d.visitor==='generate'){
    await applyCommands({op:'visitor',template:$('#guestTemplate').value,room:$('#templateRoom').value});
    showCat(s.last_id);
 }else if(d.visitor==='boss'){
    const ids=Array.from(document.querySelectorAll('input[name=bossMember]:checked'),e=>Number(e.value));
    const difficulty=$('#guestDifficulty');
    if(!difficulty.value||!difficulty.reportValidity())return;
    await applyCommands({op:'boss_victory',boss:$('#guestBoss').value,difficulty:Number(difficulty.value),ids});
    toast('已记录，本次加成在下次生成来猫后清空');
 }else{
    await applyCommands({op:d.visitor,id:Number(d.id),room:$('#guestRoom').value});
    toast(d.visitor==='accept'?'已安置':'已谢绝');
 }
}
