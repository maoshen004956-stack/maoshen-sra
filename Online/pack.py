#!/usr/bin/env python3
"""Build private, immutable, seekable MIDI packs. Input is the 00 index folder."""
import argparse, csv, hashlib, json, os, sqlite3, struct, subprocess, unicodedata, zlib
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
from collections import Counter

def digest(data): return hashlib.sha256(data).hexdigest()
def norm(s): return unicodedata.normalize('NFKC',s).lower().replace('_',' ').replace('-',' ')
def main():
    ap=argparse.ArgumentParser()
    ap.add_argument('index',type=Path)
    ap.add_argument('dest',type=Path)
    ap.add_argument('--probe',required=True)
    ap.add_argument('--pilot',action='store_true')
    a=ap.parse_args()
    html=(a.index/'查找 MIDI.html').read_text()
    rows=json.loads(html.split('const rows=',1)[1].split(',groups=',1)[0])
    with (a.index/'曲库索引.csv').open(encoding='utf-8-sig',newline='') as f:
        entries=list(csv.DictReader(f))
    if len(rows)!=len(entries): raise ValueError('index count')
    selected={}
    for row,info in zip(rows,entries):
        i=int(info['编号'])
        path=row[0]
        if (path!=info['新路径'] or path[:2] not in ['0'+str(x) for x in range(1,8)] or
            not path.endswith('.mid') or '..' in Path(path).parts or info['编号']!=f'{i:06}' or
            not Path(path).name.startswith(info['编号']+' ')): raise ValueError((i,path))
        if path[:2] in ('01','02','05'):
            if (i in selected or path.split('/')[0]!=info['分类'] or
                '/'.join(path.split('/')[1:-1])!=info['细分'] or not info['细分']):
                raise ValueError(('directory',i))
            selected[i]=(row,info)
    ids=sorted(selected)
    if a.pilot:
        # Prefer distinct branches and at least one deep path per category.
        ids=[]
        for cat,n,wanted in [('01',4,['周杰伦','欧美流行','日本','韩国']),
                              ('02',3,['钢琴与管弦乐','爵士 Jazz','布鲁斯 Blues']),
                              ('05',3,['金属 Metal','流行摇滚 Pop Rock','爵士 Jazz'])]:
            pool=[i for i in sorted(selected) if selected[i][0][0].startswith(cat)]
            if len(pool)<n:raise ValueError(('small group',cat))
            for label in wanted:
                pick=next((i for i in pool if selected[i][1]['细分'].split('/')[0]==label),pool[0])
                ids.append(pick);pool.remove(pick)
        ids.sort()
    a.dest.mkdir(mode=0o700)
    db=sqlite3.connect(a.dest/'catalog.db')
    db.executescript("""create table songs(id integer primary key,cat int, sub text, title text, sec real,bpm real,tracks int,search text,sha text,part int,off int,n int,bytes int,err int);
    create table groups(cat integer primary key,title text,count int);
    create table packs(part integer primary key,hash text,size int);""")
    p=subprocess.Popen([a.probe],stdin=subprocess.PIPE,stdout=subprocess.PIPE)
    def get(i):
        path=selected[i][0][0]
        b=(a.index.parent/path).read_bytes()
        if digest(b)!=selected[i][1]['SHA256'].lower():raise ValueError(('hash',i))
        return i,b,zlib.compress(b,7)
    counts=Counter();errors=Counter();total=0;raw=0
    with ThreadPoolExecutor(6) as pool:
        for offset in range(0,len(ids),2000):
            part=offset//2000
            name=a.dest/f'{part:04}.pack'
            sha=hashlib.sha256()
            with name.open('wb') as f:
                for i,b,z in pool.map(get,ids[offset:offset+2000]):
                    p.stdin.write(struct.pack('>I',len(b))+b);p.stdin.flush()
                    err=int(p.stdout.readline())
                    if err:errors[err]+=1
                    path,sec,bpm,tracks=selected[i][0]
                    info=selected[i][1];cat=int(path[:2]);counts[info['分类']]+=1
                    args=(i,cat,info['细分'],info['曲名或素材名'],sec,bpm,tracks,norm(path),digest(b),part,f.tell(),len(z),len(b),err)
                    db.execute('insert into songs values (?,?,?,?,?,?,?,?,?,?,?,?,?,?)',args)
                    sha.update(z); f.write(z);total+=len(z);raw+=len(b)
            db.execute('insert into packs values (?,?,?)',(part,sha.hexdigest(),name.stat().st_size))
            db.commit()
            print(offset+len(ids[offset:offset+2000]),'raw',raw,'packed',total,'exceptions',dict(errors),flush=True)
    p.stdin.close()
    if p.wait():raise ValueError('parser')
    for name,count in counts.items():
        db.execute('insert into groups values(?,?,?)',(int(name[:2]),name,count))
    db.execute('create index by_cat on songs(cat,id)')
    db.execute('create index by_folder on songs(cat,sub,id)')
    db.commit();db.close()
    (a.dest/'READY').write_text(digest((a.dest/'catalog.db').read_bytes())+'  catalog.db\n')
    print('OK',dict(counts),flush=True)
if __name__=='__main__':main()
