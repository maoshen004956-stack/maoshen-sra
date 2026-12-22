#!/usr/bin/env python3
"""Validate the actual playback stream and add alternate streams for legacy files."""
from pathlib import Path
from collections import Counter
import hashlib, sqlite3,struct,subprocess,sys,zlib
from pack import digest


def call(proc,data):
    proc.stdin.write(struct.pack('>I',len(data))+data);proc.stdin.flush()
    return proc.stdout
def clean(data):
    if data[:4]==b'RIFF' and data[8:12]==b'RMID':
        p=data.find(b'MThd',12)
        if p!=-1:data=data[p:]
    if data[:4]!=b'MThd' or len(data)<14:return data
    b=bytearray(data)
    tracks=int.from_bytes(b[10:12],'big')
    if b[9]==2 and tracks==1:b[9]=0
    if b[9]==0 and tracks>1:b[9]=1
    pos=8+int.from_bytes(b[4:8],'big')
    for i in range(tracks):
        if b[pos:pos+4]!=b'MTrk':return bytes(b)
        pos+=8+int.from_bytes(b[pos+4:pos+8],'big')
    return bytes(b[:pos])

def run(folder,probe,convert):
    validate=subprocess.Popen([probe],stdin=subprocess.PIPE,stdout=subprocess.PIPE)
    def ok(b): return bool(b) and int(call(validate,b).readline())==0
    converter=None
    db=sqlite3.connect(folder/'catalog.db')
    db.executescript("""create table if not exists sources(id integer primary key,sha text,part int,off int,n int,bytes int,err int);
    insert or ignore into sources select id,sha,part,off,n,bytes,err from songs where err<>0;""")
    tally=Counter();last=-1
    extra=folder/'9000.pack'
    with extra.open('wb') as out:
        for i,sha,part,offset,n,size,reason in db.execute('select * from sources order by id'):
            if part!=last:
                f=(folder/f'{part:04}.pack').open('rb');last=part
            f.seek(offset);data=zlib.decompress(f.read(n))
            if not digest(data)==sha:raise ValueError(i)
            play=data
            if ok(play):tally['original']+=1
            else:
                play=clean(data)
                if ok(play):tally['unwrapped']+=1
                else:
                    if not converter or converter.poll()!=None:
                        converter=subprocess.Popen([convert],stdin=subprocess.PIPE,stdout=subprocess.PIPE)
                    try:
                        r=call(converter,play)
                        play=r.read(struct.unpack('>I',r.read(4))[0])
                    except (BrokenPipeError,struct.error):
                        play=None;converter=None
                    if not ok(play):
                        raise ValueError(('unplayable',i))
                    else:tally['converted']+=1
            if data!=play:
                z=zlib.compress(play,7)
                db.execute('update songs set sha=?,part=9000,off=?,n=?,bytes=?,err=0 where id=?',(digest(play),out.tell(),len(z),len(play),i))
                out.write(z)
            else:db.execute('update songs set err=0 where id=?',(i,))
    if extra.stat().st_size:
        db.execute('insert or replace into packs values(?,?,?)',(9000,digest(extra.read_bytes()),extra.stat().st_size))
    else:extra.unlink()
    db.commit()
    print(tally,db.execute('select count(*),sum(err!=0),max(bytes) from songs').fetchone())
    db.close()
    (folder/'READY').write_text(digest((folder/'catalog.db').read_bytes())+'  catalog.db\n')
if __name__=='__main__':run(Path(sys.argv[1]),sys.argv[2],sys.argv[3])
