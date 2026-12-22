"""Use two short-lived test device files. No tokens in argv, URLs or logs."""
import hashlib,json,sqlite3,subprocess,sys,time
from pathlib import Path
base='https://music.lbiya.cn/maojam/v1/'
root=Path(sys.argv[1])
key,other=[Path(f).read_text().strip() for f in sys.argv[2:4]]
def check(ok):
    if not ok:raise RuntimeError('smoke check failed')
def post(req,device=key,path='browse',expect=200):
    time.sleep(.24)
    header='Authorization: Bearer '+device if device else ''
    response=subprocess.check_output(['curl','-sS','--max-time','20','-H','@-','-H','Content-Type: application/json','-w','%{http_code}','-d',json.dumps(req),base+path],input=header.encode())
    status=int(response[-3:])
    if status!=expect: raise ValueError((path,expect,status))
    if status==200:return json.loads(response[:-3]) if path=='browse' else response[:-3]
db=sqlite3.connect((root/'catalog.db').resolve().as_uri()+'?mode=ro',uri=True)
counts=dict(db.execute('select cat,count(*) from songs group by cat'))
post({},'',expect=401)
post({},'0'*64,expect=403)
post({},path='0000.pack',expect=404)
page=post({'limit':10})
check(page['total']==sum(counts.values()) and {g['cat']:g['count'] for g in page['groups']}==counts)
for c in range(1,8):
    check(post({'cat':c})['total']==counts.get(c,0))
first=page['items'][0]
check(post({'q':'%06d'%first['id']})['items'][0]['id']==first['id'])
check(post({'page':1,'limit':1})['items'][0]['id']==page['items'][1]['id'])
groups=post({'view':'tree'})
check({x['cat']:x['count'] for x in groups['items']}==counts)
check(groups['matches']==page['total'])
for cat in counts:
    sub,idx=db.execute('select sub,id from songs where cat=? order by length(sub)-length(replace(sub,"/","")) desc,id limit 1',(cat,)).fetchone()
    path=''
    for part in sub.split('/'):
        branch=post({'view':'tree','cat':cat,'folder':path,'q':'%06d'%idx})
        path=(path+'/'+part).lstrip('/')
        check(branch['matches']==1 and branch['items'][0]['path']==path)
    check(post({'view':'tree','cat':cat,'folder':sub,'q':'%06d'%idx})['items'][0]['id']==idx)
    check(post({'cat':cat,'folder':sub+'X','q':'%06d'%idx})['total']==0)
check(post({'folder':'../','cat':1},expect=400)==None)
check(post({'cat':1,'folder':'周杰伦','q':'七里香 000170'})['total']==1)
check(post({'cat':1,'folder':'日本','q':'000170'})['total']==0)
check(post({'q':'韩国 Wonder Girls Nobody'})['total']>=1)
check(post({'cat':5,'folder':'流行摇滚 Pop Rock','q':'EZD FILLS'})['total']>=1)
check(post({'cat':1,'q':'000002'})['total']==0)
check(post({'tempo':4,'duration':1})['total']==db.execute('select count(*) from songs where bpm>=120 and bpm<140 and sec>=0 and sec<30').fetchone()[0])
print('Verified categories, ID, text, BPM, paging, auth, private paths',counts,flush=True)
items=page['items'] if page['total']==10 else [post({'q':'%06d'%idx})['items'][0] for idx, in db.execute('select min(id) from songs group by cat union select max(id) from songs group by cat union select min(id) from sources')]
for i,item in enumerate(items):
    req={k:item[k] for k in ('id','ticket')}
    if not i:
        post(dict(req,id=req['id']+1),key,'fetch',403)
        post(req,other,'fetch',403)
    data=post(req,key,'fetch')
    check(data.startswith(b'MThd') and len(data)==item['bytes'] and hashlib.sha256(data).hexdigest()==item['sha']==db.execute('select sha from songs where id=?',(item['id'],)).fetchone()[0])
    if not i:post(req,key,'fetch',409)
print('Verified files',len(items),'and ticket binding + replay rejection',flush=True)
if page['total']==10:
    for i in range(3):
        item=post({'limit':1})['items'][0]
        post({k:item[k] for k in ('id','ticket')},key,'fetch',429 if i==2 else 200)
    print('Rate limit verified')
