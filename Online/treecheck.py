"""Walk every page of the real browse API offline and compare with the catalogue."""
import sqlite3,sys
from pathlib import Path
from service import browse

def check(ok):
    if not ok:raise RuntimeError('unexpected tree contents or page size')

def check_tree(root):
    db=sqlite3.connect((root/'catalog.db').resolve().as_uri()+'?mode=ro&immutable=1',uri=True)
    db.row_factory=sqlite3.Row
    expected={idx:(cat,sub) for idx,cat,sub in db.execute('select id,cat,sub from songs where err=0')}
    seen=set()
    folders=set()
    def visit(cat,path,count):
        check((cat,path) not in folders)
        folders.add((cat,path))
        entries=[]
        page=0
        while True:
            response=browse(db,dict(cat=cat,folder=path,view='tree',page=page,limit=30),'offline')
            check(response['matches']==count and response['total']>=1)
            entries.extend(response['items'])
            if len(entries)>=response['total']:break
            check(len(response['items'])==30)
            page+=1
        check(len(entries)==response['total'])
        n=0
        for row in entries:
            if row.get('folder'):
                check(row['count']>0)
                if cat:
                    check(row['cat']==cat and row['path']=='/'.join(filter(None,[path,row['title']])))
                visit(row['cat'],row['path'],row['count'])
                n+=row['count']
            else:
                check(row['id'] not in seen and expected[row['id']]==(cat,path))
                seen.add(row['id'])
                n+=1
        check(n==count)
    visit(0,'',len(expected))
    check(seen==expected.keys())
    print('Verified',len(folders)-1,'folders and',len(seen),'distinct playable IDs')
    db.close()

if __name__=='__main__':check_tree(Path(sys.argv[1]))
