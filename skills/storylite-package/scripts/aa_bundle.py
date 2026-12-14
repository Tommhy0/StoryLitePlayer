"""Bundle a local AA project with only referenced custom media. Python 3.10+."""
import argparse, json, os, re, shutil, tempfile
from collections import defaultdict
from pathlib import Path
from xxhash32 import hash_name

IMAGE = ('.png','.webp','.jpg','.jpeg')
AUDIO = ('.ogg','.wav','.mp3','.m4a')
GROUPS = {'Bg':'backgrounds','Sound':'sounds','Voice':'voices','Popup':'popups',
          'Bgm':'music','BgEffect':'effects','Character':'characters','BgSpine':'backgrounds'}

def seq(x):
    return x.get('$values',[]) if isinstance(x,dict) else x or []

def read(path):
    if path.stat().st_size > 32*1024*1024:
        raise ValueError('文件超过 32 MiB')
    return json.loads(re.sub(r'^AAP2?\r?\n','',path.read_text(encoding='utf-8-sig')))

def safe(root, raw):
    name = str(raw).replace('\\','/').removeprefix('./')
    if not name or re.search(r'[:?#\x00-\x1f]',name) or any(
            part in ('','.','..') or part.endswith((' ','.')) or (os.path.isreserved(part) if hasattr(os.path,'isreserved') else Path(part).is_reserved())
            for part in name.split('/')):
        raise ValueError('资源路径无效或越界')
    path = (root/name).resolve()
    if not path.is_relative_to(root):
        raise ValueError('资源链接超出允许目录')
    return path

def references(data):
    refs = defaultdict(set)
    def add(group, val):
        if val and isinstance(val,(str,int)):
            refs[group].add(str(val))
    nodes = seq(data.get('nodes'))
    if not nodes or (data.get('FormatVersion') or 1)>2:
        raise ValueError('不是受支持的 AA 工程')
    add('backgrounds',data.get('PreviewBgName'))
    for node in nodes:
        lines = list(seq(node.get('Scripts')))
        if isinstance(node.get('NeScriptDirty'),dict):
            lines.append(node['NeScriptDirty'])
        for line in lines:
            for field,group in [('bgFriendlyName','backgrounds'),('bgName','backgrounds'),
                    ('sound','sounds'),('voice','voices'),('LineId','voices'),
                    ('popup','popups'),('bgEffect','effects'),('bgmId','music')]:
                if field!='bgmId' or line.get(field)!=999:
                    add(group,line.get(field))
            for c in seq(line.get('characters')):
                if c: add('characters',c.get('name'))
    return refs

def index(root):
    table = defaultdict(dict)
    manifest = safe(root,'manifest.json')
    m = read(manifest) if manifest.is_file() else {}
    for prefix,group in GROUPS.items():
        for raw in seq(m.get(prefix+'Overrides')):
            v = {'Path':raw} if isinstance(raw,str) else raw
            path = next((v.get(k) for k in ('SpinePortraitPath','PortraitPath','Path','FilePath') if v.get(k)), '')
            stem = Path(path.replace('\\','/')).stem
            keys = {str(v[k]) for k in ('Identifier','Id','ID','Name','BgmId') if v.get(k) is not None}
            if group=='characters' and v.get('Identifier'):
                keys = {str(v['Identifier'])}
            elif stem:
                keys.add(stem)
                if group in ('backgrounds','music','effects'):
                    h = hash_name(stem)
                    keys.update([str(h),str(h-2**32 if h>=2**31 else h)])
                if group=='music' and re.fullmatch(r'(?:theme_)?\d+',stem,re.I):
                    keys.add(str(int(stem.split('_')[-1])))
            for key in keys:
                if key:
                    table[group].setdefault(key.casefold(),(path,v))
    return table

def bundle(source, output, extra, global_pack):
    source = source.resolve()
    if source.suffix.lower() not in ('.aap','.aap2') or output.exists():
        raise ValueError('需要 .aap/.aap2 和不存在的新输出目录')
    data = read(source)
    refs = references(data)
    name = source.stem
    roots = [source.with_suffix('')]
    project = data.get('ProjectName')
    if project and re.fullmatch(r'[^/\\:?#]+',project) and project not in ('.','..'):
        roots.append(safe(source.parent,project))
    roots.extend(extra)
    if global_pack:
        if source.parent.name.lower()=='projects':
            roots.append(source.parent.parent/'overrides')
        roots.append(Path.home()/'AppData/LocalLow/foxxlight/AzureArchive/data/overrides')
    for root in extra:
        if not root.is_dir(): raise ValueError('指定的资源目录不存在 '+str(root))
    packs = {}
    for r in roots:
        if r.is_dir() and r.resolve() not in packs:
            if r==source.with_suffix('') and r.resolve().parent!=source.parent:
                raise ValueError('同名目录链接越界')
            packs[r.resolve()] = index(r.resolve())
    output.parent.mkdir(parents=True,exist_ok=True)
    with tempfile.TemporaryDirectory(dir=output.parent) as temp:
        stage = Path(temp)/'bundle'
        dest = stage/'Fanmade'/name
        dest.mkdir(parents=True)
        shutil.copyfile(source,dest.parent/source.name)
        meta = {'title':name+' · 自定义资源','scope':name,'stage':{'tracks':{}}}
        report = {'missing':[], 'unmatched':{}, 'warnings':[]}
        copied = {}
        def copy(path):
            if path not in copied:
                target = dest/'media'/str(len(copied)+1)/path.name
                target.parent.mkdir(parents=True)
                shutil.copyfile(path,target)
                copied[path] = target.relative_to(dest).as_posix()
            return copied[path]
        def find(root,path,extensions):
            if not path: return
            ext = Path(path).suffix.lower()
            for suffix in ([''] if ext in extensions else extensions):
                candidate = safe(root,path+suffix)
                if candidate.is_file() and candidate.stat().st_size:
                    return candidate
        for group,keys in refs.items():
            for key in sorted(keys):
                found = declared = False
                for root,table in packs.items():
                    entry = table[group].get(key.casefold())
                    if not entry:
                        if group!='voices' or not re.fullmatch(r'[\w .()-]+',key): continue
                        entry = ('voices/'+key,{})
                    else: declared = True
                    path,v = entry
                    extensions = AUDIO if group in ('sounds','voices','music') else IMAGE
                    if group in ('characters','backgrounds') and path and find(root,path,('.skel',)):
                        base = re.sub(r'\.skel$','',path,flags=re.I)
                        for ext in ('.skel','.atlas','.atlas.txt','.png','.webp'):
                            piece = find(root,base,(ext,))
                            if piece: copy(piece)
                        report['warnings'].append(key+' 为 Spine，播放器不能直接播放骨骼，仅尝试静态替代')
                        path = v.get('SmallPortraitPath') or v.get('ImagePath') or ''
                    media = find(root,path,extensions)
                    if not media: continue
                    rel = copy(media)
                    value = rel
                    if group=='characters':
                        value = {'image':rel,'name':v.get('Name') or key}
                    if group=='music':
                        meta['stage']['tracks'][key] = [v.get('LoopStartTime',0),v.get('LoopEndTime',0),v.get('Volume',1)]
                    meta.setdefault(group,{})[key] = value
                    found = True
                    break
                if not found:
                    if declared: report['missing'].append([group,key])
                    else: report['unmatched'].setdefault(group,[]).append(key)
        report['files'] = len(copied)
        for path,obj in [(dest/'resources.json',meta),(stage/'report.json',report)]:
            path.write_text(json.dumps(obj,ensure_ascii=False,indent=2,allow_nan=False),encoding='utf-8')
        stage.rename(output)
    print(output,'媒体文件',len(copied),'清单缺失',len(report['missing']),'警告',len(report['warnings']))
    return report

if __name__=='__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('source',type=Path)
    parser.add_argument('output',type=Path)
    parser.add_argument('--pack',action='append',type=Path,default=[])
    parser.add_argument('--no-global',action='store_true')
    args = parser.parse_args()
    try:
        result = bundle(args.source,args.output,args.pack,not args.no_global)
    except (ValueError,TypeError,AttributeError,OSError) as error:
        parser.error(str(error))
    if result['missing']: raise SystemExit(2)

