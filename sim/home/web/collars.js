'use strict';
const jobNames={Fighter:'战士',Hunter:'猎手',Mage:'法师',Medic:'牧师',Tank:'坦克',Thief:'盗贼',
 Colorless:'无色',Monk:'武僧',Butcher:'屠户',Druid:'德鲁伊',Tinkerer:'工匠',Necromancer:'死灵法师',Psychic:'灵能士',Jester:'小丑'};
const chapterNames={meatworld:'肉世界',endoftime:'时间尽头',alley:'小巷',sewers:'下水道',boneyard:'墓园',moon:'月球',bunker:'地堡',crater:'陨石坑',core:'地核',lab:'实验室',dimensionx:'裂隙',junkyard:'汽车坟场',caves:'山洞',desert:'沙漠',iceage:'冰河时代',jurassic:'侏罗纪',future:'达斯·弗彻',theend:'终结',hardpath:'困难路线'};
const jobName=k=>jobNames[k]||k||'未指定';
function tripChapters(){
 return '<details><summary>已完成章节 · 地图与职业</summary><p class="hint">只选择这次实际通关的章节。返家后到 NPC 任务查看对话与地图标记。</p><label><input type="checkbox" id="tripVictory"> 整次冒险成功 · 成功次数 +1，检查联系人解锁</label><div class="row">'+
 data.chapters.map(chapter=>'<label><input type="checkbox" name="tripChapter" value="'+esc(chapter)+'"> '+esc(chapterNames[chapter]||chapter)+(data.class_chapters[chapter]?' · '+esc(jobName(data.class_chapters[chapter].job)):'')+'</label>').join('')+'</div></details>';
}
function collarPanel(){
 const c=ins.collars;
 const badges=list=>list.map(k=>'<span class="chip">'+esc(jobName(k))+'</span>').join('');
 const pending=Object.entries(c.pending).map(([k,row])=>'<button data-jobclaim="'+esc(k)+'">完成'+esc(jobName(row.job))+'解锁对话</button>').join('');
 const detail=Object.entries(data.jobs).filter(([k])=>k!=='Colorless').map(([k,v])=>{
   const mods=v.map((n,i)=>n?['力','敏','体','智','速','魅','运'][i]+(n>0?'+':'')+n:'').filter(Boolean);
   const chapter=Object.keys(data.class_chapters).find(x=>data.class_chapters[x].job===k);
   const source=chapter?chapterNames[chapter]:'初始职业';
   return '<div class="split"><span>'+esc(jobName(k))+' · '+esc(k)+'</span><span>'+esc(mods.join('　')||'无固定加成')+'</span><small>'+esc(source)+(c.base.includes(k)?' · 已解锁':'')+'</small></div>';
 }).join('');
 return '<section class="card stack" id="collars"><div class="split"><h2>职业与空白项圈</h2><span class="chip">'+c.base.length+' 个职业 · '+c.count+' 个额外名额</span></div>'+
 '<div class="row">已解锁　'+(badges(c.base)||'暂无')+'</div>'+
 '<div class="row">本日额外　'+(badges(c.extra)||'暂无')+'</div>'+
 (pending?'<div class="row">'+pending+'</div>':'')+
 '<p class="hint">'+(c.unknown?'有 '+c.unknown+' 个名额尚无可用职业。':'')+
 (c.expected_draws===null?'开启商店后才会每日刷新。':'购入时立即抽取，次晨重新分配。'+(c.count&&c.base.length?'下次刷新时，指定一个已解锁职业，至少额外出现一次的概率为 '+pct(c.next_extra_probability)+'。':'')+
 '该阶段平均消耗 '+fmt(c.expected_draws)+' 次主随机调用。')+'</p>'+
 '<details><summary>职业来源与固定七维加成</summary><div class="list">'+detail+'</div></details></section>';
}
async function claimJob(chapter){
 await applyCommands({op:'class_unlock',chapter});
 toast('已解锁'+jobName(data.class_chapters[chapter].job)+'，下次抽取生效');
}
