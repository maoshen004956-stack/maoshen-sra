"""Check a release before switching the active catalogue."""
from pathlib import Path
from hashlib import sha256
import sqlite3, zlib, sys
def check(ok):
    if not ok: raise ValueError('MaoJam catalogue verification failed')

root=Path(sys.argv[1]).resolve()
expected=int(sys.argv[2])
dbpath=root/'catalog.db'
check((root/'READY').read_text().split()[0]==sha256(dbpath.read_bytes()).hexdigest())
db=sqlite3.connect(dbpath.as_uri()+'?mode=ro&immutable=1',uri=True)
check(db.execute('pragma integrity_check').fetchone()==('ok',))
counts=dict(db.execute('select cat,count(*) from songs group by cat'))
check(counts==dict(db.execute('select cat,count from groups')))
check(set(counts)=={1,2,5} and sum(counts.values())==expected)
check(db.execute('select count(*) from songs where err!=0').fetchone()==(0,))
tables=['songs']
if db.execute("select 1 from sqlite_master where name='sources'").fetchone():
    tables+=['sources']
    check(not db.execute('select id from sources except select id from songs').fetchone())
for table in tables:
    check(not db.execute('select part from '+table+' except select part from packs').fetchone())
files={'READY','catalog.db'}
for p,digest,size in db.execute('select * from packs'):
    name='%04d.pack'%p
    files.add(name)
    content=(root/name).read_bytes()
    check(len(content)==size and sha256(content).hexdigest()==digest)
    ranges=[]
    for table in tables:
        for off,n,sz,h in db.execute('select off,n,bytes,sha from '+table+' where part=?',(p,)):
            data=zlib.decompress(content[off:off+n])
            check(len(data)==sz and sha256(data).hexdigest()==h)
            if table=='songs':check(data.startswith(b'MThd'))
            ranges.append((off,n))
    pos=0
    for off,n in sorted(ranges):
        check(pos==off)
        pos+=n
    check(pos==size)
check(files=={f.name for f in root.iterdir()})
print('Verified',counts)
