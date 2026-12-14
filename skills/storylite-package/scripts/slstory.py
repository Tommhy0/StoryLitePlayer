"""StoryLite v1 builder and independent verifier. Python 3.10+, standard library only."""
import argparse, gzip, json, shutil, struct, tempfile, io
from pathlib import Path

LIMIT = 32 * 1024 * 1024
IMAGE = {'.jpg','.jpeg','.png','.webp'}
AUDIO = {'.ogg','.mp3','.wav','.m4a'}

def require(ok, msg):
    if not ok:
        raise ValueError(msg)

def unique(pairs):
    result = {}
    for k, v in pairs:
        require(k not in result, f'duplicate key: {k}')
        result[k] = v
    return result

def load(data):
    return json.loads(data.decode('utf-8-sig'), object_pairs_hook=unique,
                      parse_constant=lambda s: require(False, 'invalid number'))

def check_path(s):
    require(isinstance(s,str) and 0<len(s)<=512 and not any(c in ':\\?#' or ord(c)<32 for c in s)
            and not {'', '.', '..'}.intersection(s.split('/')), f'unsafe path: {s}')

def graph(ep):
    require(ep['title'].strip() and ep['nodes'], 'empty episode')
    index = {}
    for n in ep['nodes']:
        key = n['id']
        require(isinstance(key,str) and key and key not in index, f'invalid node: {key}')
        index[key] = n
        if 'options' in n:
            require(n['options'] and not n.get('next'), f'choice and next: {key}')
            require(sum(bool(o.get('default')) for o in n['options'])<=1, 'multiple defaults')
        for opt in n.get('options',[]):
            require(opt['text'].strip() and opt['to'], 'empty choice')
        for line in n.get('lines',[]):
            require(isinstance(line['text'],str) and len(line['text'].encode('utf-16-le'))<=131072, 'invalid text')
            require(line.get('mode','dialogue') in ('dialogue','caption','place'), 'invalid mode')
            actors=line.get('actors',[])
            require(len(actors)<=5, 'at most five actors')
            for actor in actors:
                require(actor['key'].strip() and actor.get('slot',3) in range(1,6),'invalid actor')
    seen=set()
    todo=[ep['start']]
    while todo:
        k=todo.pop()
        require(k in index,f'missing target: {k}')
        if k in seen:
            continue
        seen.add(k)
        n=index[k]
        if 'next' in n:
            todo.append(n['next'])
        todo.extend(o['to'] for o in n.get('options',[]))
    require(len(seen)==len(index),f'unreachable nodes: {set(index)-seen}')
    done=set()
    for node in index:
        chain=set()
        while node and node not in done:
            require(node not in chain,f'automatic loop: {node}')
            chain.add(node)
            node=index[node].get('next')
        done.update(chain)
    require(any(n.get('lines') or n.get('options') for n in index.values()),'empty graph')

def validate(d, legacy=False):
    require(d['version']==1 and d['kind'] in ('official','fan','resources') and d['title'].strip(),'invalid metadata')
    if 'catalog' in d:
        require(legacy and d['kind']=='official' and len(d['catalog'])==3,'catalog is reserved for the offline collection')
        for group in d['catalog']:
            for v in group:
                for ep in v['items']:
                    require('story/'+str(ep[0])+'.json' in d['files'],'missing episode')
    elif d['kind']!='resources':
        require(d['episodes'],'no episodes')
        for ep in d['episodes']:
            graph(ep)
    media={}
    def add(s, allowed):
        check_path(s)
        require(Path(s).suffix.lower() in allowed,'unsupported media: '+s)
        media[s]=None
    for field in ('backgrounds','music','sounds'):
        for s in d.get(field,{}).values():
            add(s,IMAGE if field=='backgrounds' else AUDIO)
    for actor in d.get('characters',{}).values():
        if 'image' in actor:
            add(actor['image'],IMAGE)
        for s in actor.get('faces',{}).values():
            add(s,IMAGE)
    require(len({s.lower() for s in media})==len(media),'case collision')
    return sorted(media)

def verify(path):
    with path.open('rb') as stream:
        magic,size=struct.unpack('<4sI',stream.read(8))
        require(magic==b'SLS1' and size<=LIMIT,'bad header')
        d=load(stream.read(size))
        refs=validate(d,True)
        files=d.get('files',{})
        require(set(refs)<=set(files),'missing media')
        seen=set()
        end=0
        for name,(off,length) in sorted(files.items(),key=lambda item:item[1][0]):
            check_path(name)
            require(name.lower() not in seen and type(off)==type(length)==int and off==end and length>0,'bad range or duplicate: '+name)
            seen.add(name.lower())
            end+=length
        require(path.stat().st_size==8+size+end,'truncated or trailing bytes')
        count=sum(len(v['items']) for c in d.get('catalog',[]) for v in c)+len(d.get('episodes',[]))
        print(f"OK {d['kind']} / {d['title']} / {count} episodes / {len(files)} assets / {path.stat().st_size} bytes")

def validate_text(item):
    if isinstance(item,str):
        require(not item.strip().lower().startswith(('data:', 'http://','https://')), 'local reference required')
    elif isinstance(item,dict):
        for k,v in item.items():
            require(k not in ('files','image','base64','bytes','audioData','dataUrl','assets'), 'embedded media forbidden')
            validate_text(v)
    elif isinstance(item,list):
        for v in item:
            validate_text(v)

verify_v1=verify
def verify(path):
    with path.open('rb') as f:
        magic,n=struct.unpack('<4sI',f.read(8))
        if magic==b'SLS1':
            return verify_v1(path)
        require(magic==b'SLS2' and 0<n<=LIMIT,'invalid SLS2 header')
        d=load(f.read(n))
        validate_text(d)
        require(d['version']==2 and d['kind'] in ('fan','official') and d['title'].strip(),'invalid metadata')
        blocks=d['blocks']
        episodes={ep['key']:ep['title'] for ep in d.get('episodes',[])}
        if 'section' in d:
            require(d['kind']=='official' and d['section'] in range(3),'invalid section')
            for v in d['volumes']:
                for ep in v['items']:
                    require('story/'+str(ep[0])+'.json' in blocks,'missing episode')
                    if ep[4]:
                        require('momo/'+v['key']+'.json' in blocks,'missing chat')
        else:
            require(episodes and set(episodes)==set(blocks),'episode index mismatch')
        for key,(off,length,size) in blocks.items():
            require(off==f.tell()-8-n and 0<length<=LIMIT+65536 and 0<size<=LIMIT,'bad chunk range')
            data=f.read(length)
            require(len(data)==length,'truncated block')
            with gzip.GzipFile(fileobj=io.BytesIO(data)) as gz:
                raw=gz.read(size+1)
            require(len(raw)==size,'bad decoded length')
            block=load(raw)
            if key in episodes:
                validate_text(block)
                first,code=block
                nodes=[]
                for i,(lines,nxt,options) in enumerate(code):
                    node=dict(id=str(i),lines=lines)
                    if nxt!=-1:
                        node['next']=str(nxt)
                    if options:
                        node['options']=[dict(text=t,to=str(target),default=flag) for t,target,flag in options]
                    nodes.append(node)
                graph(dict(title=episodes[key],start=str(first),nodes=nodes))
        require(not f.read(1),'trailing bytes')
        print(f"OK SLS2 / {d['title']} / {len(blocks)} blocks / {path.stat().st_size} bytes")

def dump(item):
    return json.dumps(item,ensure_ascii=False,separators=(',',':'),allow_nan=False).encode()

def build(source,out):
    require(out.suffix.lower()=='.slstory' and not out.exists(),'choose a new .slstory output file')
    d=load(source.read_bytes())
    require(set(d)<={'version','title','kind','reader','project','episodes'},'put media mappings in Resources/resources.json')
    require(d.get('version',2) in (1,2) and d['kind'] in ('fan','official') and d['title'].strip() and d['episodes'],'invalid project')
    validate_text(d)
    head={k:v for k,v in d.items() if k!='episodes'}
    head.update(version=2,episodes=[],blocks={})
    out.parent.mkdir(parents=True,exist_ok=True)
    with tempfile.TemporaryDirectory(dir=out.parent) as tmp:
        path=Path(tmp)/'temp.slstory'
        with tempfile.TemporaryFile(dir=tmp) as body:
            for i,ep in enumerate(d['episodes']):
                graph(ep)
                ids={node['id']:j for j,node in enumerate(ep['nodes'])}
                code=[]
                for node in ep['nodes']:
                    options=[[o['text'],ids[o['to']],bool(o.get('default'))] for o in node.get('options',[])]
                    code.append([node.get('lines',[]),ids.get(node.get('next'),-1),options])
                raw=dump([ids[ep['start']],code])
                require(len(raw)<=LIMIT,'episode too large')
                part=gzip.compress(raw,compresslevel=4,mtime=0)
                key='episode/'+str(i)
                head['episodes'].append(dict(title=ep['title'],key=key))
                head['blocks'][key]=[body.tell(),len(part),len(raw)]
                body.write(part)
            header=dump(head)
            body.seek(0)
            with path.open('wb') as writer:
                writer.write(struct.pack('<4sI',b'SLS2',len(header))+header)
                shutil.copyfileobj(body,writer)
        verify(path)
        with path.open('rb') as src,out.open('xb') as dst:
            shutil.copyfileobj(src,dst)

if __name__=='__main__':
    cli=argparse.ArgumentParser()
    sub=cli.add_subparsers(dest='cmd',required=True)
    pack=sub.add_parser('pack')
    pack.add_argument('manifest',type=Path)
    pack.add_argument('output',type=Path)
    sub.add_parser('verify').add_argument('package',type=Path)
    args=cli.parse_args()
    try:
        if args.cmd=='pack':
            build(args.manifest,args.output)
        else:
            verify(args.package)
    except (OSError,ValueError,TypeError,KeyError,AttributeError,struct.error) as exc:
        cli.error(str(exc))
