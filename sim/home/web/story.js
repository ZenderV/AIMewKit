'use strict';
const storyNames={organ_intro:"回收处介绍",butch_tips_intro:"布奇的冒险提示",
 beanies_begin_accepting_cats:'比尼斯博士 · 开始收猫', beanies_future_intro:'比尼斯博士 · 达斯·弗彻',
 beanies_jurassic_intro:'比尼斯博士 · 侏罗纪', beanies_lab_intro:'比尼斯博士 · 实验室',
 beanies_theend_intro:'比尼斯博士 · 终结', butch_boneyard_intro:'布奇 · 墓园',
 frank_caves_intro:'弗兰克 · 山洞', jack_desert_intro:'杰克 · 沙漠', organ_boneyard_intro:'墓园介绍 · Organ'
};
function mapTitle(flag){
 const name=flag.replace(/Unlocked$/,'').toLowerCase();
 return name==='hardpath'?'困难路线':chapterNames[name]||flag;
}
function storyTitle(k){
 if(k==="trigger_butch_tips")return "布奇的冒险提示";
 const row=data.story_rules[k];
 if(k==='unlock_tracy')return '特蕾茜';
 if(k==='unlock_jack')return '杰克';
 return row?.set_mapgen_flag?mapTitle(row.set_mapgen_flag):k==='unlock_beanies'?'比尼斯博士':k;
}
function storyPanel(){
 const v=s.story;
 if(!v)return '';
 const muted=' <span class="hint">待解锁</span>';
 const sequence=row=>{
   const k=row[1],label=esc(storyNames[k]||k);
   if(k.startsWith('class_unlock_'))return '<button data-tab="shops">职业对话 · '+label+'</button>';
   if(!data.story_dialogs.includes(k))return '<span class="chip">'+label+'</span>';
   if(k==='beanies_begin_accepting_cats'&&!v.beanies.unlocked)return label+muted;
   return '<button data-finishdialog="'+esc(k)+'">完成 · '+label+'</button>';
 };
 const progress=Object.entries(v.tracks).map(([k,seen])=>{
    const need=data.story_rules[k].needs;
    const parts=need.map(x=>(seen.includes(x)?'✓ ':'○ ')+esc(chapterNames[x]||x));
    return '<div class="split"><b>'+esc(storyTitle(k))+'</b><span>'+parts.join('　')+'</span></div>';
 }).join('');
 return '<section class="card stack" id="story"><div class="split"><h2>章节与家园对话</h2><span class="chip">待播 '+v.pending.length+' · 已播 '+v.played.length+'</span></div>'+
 '<div class="row">地图标记　'+(v.map_flags.map(x=>'<span class="chip">'+esc(mapTitle(x))+'</span>').join('')||'暂无')+'</div>'+
 (v.pending.length?'<div class="row">'+v.pending.map(sequence).join('')+'</div>':'')+
 (v.contacts_tomorrow?.length?'<div>次晨到访　'+v.contacts_tomorrow.map(k=>esc(storyTitle('unlock_'+k))).join('、')+'</div>':'')+
 (v.beanies.scheduled?'<div>比尼斯博士将于次晨到访</div>':'')+
 (v.tomorrow.length?'<div>次晨加入　'+v.tomorrow.map(k=>esc(storyNames[k]||k)).join('、')+'</div>':'')+
 (v.popups.length?'<div class="row">'+v.popups.map(k=>'<button data-dismissnote="'+esc(k)+'">确认提示 · '+esc(storyTitle(k))+'</button>').join('')+'</div>':'')+
 '<details><summary>双章节要求与记录</summary><div class="list">'+progress+'</div><p class="hint">通关信息来自返家计划。这里只记录剧情结果，不播放过场。未支持的对话以原始编号显示。</p><pre>'+esc(pretty(v))+'</pre></details></section>';
}
async function storyAction(d){
 const cmd=d.finishdialog?{op:'dialog_finish',sequence:d.finishdialog}:{op:'dismiss_popup',task:d.dismissnote};
 await applyCommands(cmd);
 toast(d.finishdialog?'对话已完成':'提示已确认');
}
