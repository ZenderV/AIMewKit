"""Generate all three NPC tables from the target game's own configuration."""
import re

def generate_favor(path,*,beta=False):
    favor=path.read_text(encoding='utf-8-sig')
    favor=re.sub(r'(?s)/\*.*?\*/|//[^\n]*','',favor)
    groups=re.findall(r'(?ms)^([A-Z]\w+)\s*\{(.*?)^\}',favor)
    assert [k for k,_ in groups]==['Beanies','Butch','Tink','Frank','Jack','Tracy','OrganGrinder','Steven']
    tasks=[]
    edges=[]
    rewards=[]
    reward_names={
        'BEANIES_INTRO':'首件博士任务物品','BEANIES_REPEAT':'新博士任务物品',
        'BUTCH_UPGRADE':'扩大仓库','TINK_BOW':'汀可的蝴蝶结','TINK_BASESTATS':'查看基础属性',
        'TINK_INBREEDING':'查看近交与家谱','TINK_SEXUALITY':'查看偏好与性欲','TINK_TAGS':'添加猫咪标记',
        'TINK_AGRESSION':'查看攻击性','TINK_RELATIONSHIPS':'查看喜恶关系','TINK_MAX':'金币',
        'FRANK_ATTIC':'开放阁楼','FRANK_ROOM':'扩建房屋','FRANK_PARASITE':'随机寄生虫',
        'JACK_UPGRADE':'增加家具货位','JACK_MAX':'提高稀有家具机会',
        'TRACY_FOOD':'上架食物储藏箱','TRACY_COLLAR':'上架空白项圈','TRACY_IDOL':'上架随机雕像','TRACY_RARE':'上架稀有物品',
    }
    for npc,(name,body) in enumerate(groups[:6]):
        chain=re.findall(r'(?ms)^\t(\w+)\s*\{(.*?)^\t\}',body)
        for pos,(key,part) in enumerate(chain):
            value,=re.findall(r'(?m)^\s*favor\s+(\d+)\b',part)
            tasks.append('{"'+key+'",{'+str(npc)+','+value+'}},')
            code,=re.findall(r'(?m)^\s*reward_text\s+"FAVOR_(\w+)"',part)
            title=reward_names[code]
            if code=='FRANK_ROOM':
                title={'house_upgrade_mediumhouse':'开放一楼小房','house_upgrade_largehouse':'开放二楼大房',
                       'house_upgrade_4throom':'开放二楼小房'}[key]
            def field(k):
                v=re.findall(r'(?m)^\s*'+k+r'\s+(\d+)\b',part)
                return int(v[0]) if v else 0
            tail=bool(re.search(r'(?m)^\s*level_display\s+max\b',part))
            rewards.append('{"%s",{"%s",%s,%d,%d,%d,%d,%d}},'%(key,title,str(tail).lower(),
                field('required_act'),field('required_chapter'),field('required_difficulty'),field('required_age'),field('cost')))
            repeat=re.findall(r'(?m)^\s*repeat\s+(\d+|infinite)\b',part)
            if repeat:edges.append('{"'+key+'","'+key+'"},')
            if pos+1<len(chain) and repeat!=['infinite']:
                edges.append('{"'+key+'","'+chain[pos+1][0]+'"},')
    assert (len(tasks),len(edges))==((58,62) if beta else (57,60))
    assert not any('basement' in k for k in tasks)
    if beta:
        assert '{"tink_max_repeating_quick",{2,10}},' in tasks
        assert '{"tink_max_repeating","tink_max_repeating_quick"},' in edges
        assert '{"tink_max_repeating_quick","tink_max_repeating_quick"},' in edges
    return {name+'.inl':'\n'.join(lines) for name,lines in
            [('favor',tasks),('rewards',edges),('reward_info',rewards)]}
