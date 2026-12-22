#!/usr/bin/env python3
"""Private MaoJam catalogue. Only listen on loopback, behind the TLS proxy."""
import hashlib, hmac, json, os, re, secrets, sqlite3, time, unicodedata, zlib
from contextlib import closing
from http.server import BaseHTTPRequestHandler,ThreadingHTTPServer
from pathlib import Path

ROOT=Path(os.environ.get("MAOJAM_ROOT","/opt/maojam"))
STATE=Path(os.environ.get("MAOJAM_STATE","/var/lib/maojam"))
SECRET=secrets.token_bytes(32)
PREFIX='/maojam/v1/'
def norm(s):return unicodedata.normalize('NFKC',s).lower().replace('_',' ').replace('-',' ')
def sha(b):return hashlib.sha256(b).hexdigest()
def integer(v,lo,hi):
    if type(v)!=int or not lo<=v<=hi:raise ValueError()
    return v

def allowed(user,ip,fetch,ticket):
    # Sliding windows, persisted across worker restarts. No raw credentials or IPs.
    now=int(time.time())
    with closing(sqlite3.connect(STATE/'limits.db',timeout=3)) as db,db:
        db.execute('begin immediate')
        db.execute('delete from usage where at<?',(now-86400,))
        for who,minute,day in [(user,12 if fetch else 60,180 if fetch else 2500),
                               (sha(ip.encode()),36 if fetch else 150,600 if fetch else 6000)]:
            row=db.execute('select count(*),sum(at>?) from usage where who=? and fetch=?',(now-60,who,fetch)).fetchone()
            if row[0]>=day or (row[1] or 0)>=minute:return 429
        if fetch and db.execute('select 1 from usage where ticket=?',(ticket,)).fetchone():return 409
        db.executemany('insert into usage values(?,?,?,?)',[(now,user,fetch,ticket),(now,sha(ip.encode()),fetch,None)])
    return 200

def sign(user,idx,stamp):
    return hmac.digest(SECRET,f'{user}|{idx}|{stamp}'.encode(),'sha256').hex()

def browse(db,req,user):
    cat=integer(req.get('cat',0),0,7)
    page=integer(req.get('page',0),0,200000)
    limit=integer(req.get('limit',12),1,30)
    duration=integer(req.get('duration',0),0,4)
    tempo=integer(req.get('tempo',0),0,5)
    view=req.get('view','songs')
    folder=req.get('folder','')
    if view not in ('songs','tree') or not isinstance(folder,str) or len(folder)>384:raise ValueError()
    if folder and (not cat or any(x in ('','.','..') for x in folder.split('/'))):raise ValueError()
    q=req.get('q','')
    if not isinstance(q,str) or len(q)>96:raise ValueError()
    tokens=norm(q).split()
    if len(tokens)>10:raise ValueError()
    where=['err=0'];args=[]
    if cat:where.append('cat=?');args.append(cat)
    if folder:
        # Exact component boundaries. User input never becomes a filesystem path.
        where.append("(sub=? or instr(sub,?)=1)")
        args.extend([folder,folder+'/'])
    if duration:where.append(['','sec>=0 and sec<30','sec>=30 and sec<60','sec>=60','sec>=180'][duration])
    if tempo:where.append(['','bpm>0 and bpm<80','bpm>=80 and bpm<100','bpm>=100 and bpm<120','bpm>=120 and bpm<140','bpm>=140'][tempo])
    for t in tokens:
        if re.fullmatch('[0-9]{6}',t):where.append('id=?');args.append(int(t))
        else:where.append('instr(search,?)>0');args.append(t)
    base=' from songs where '+' and '.join(where)
    groups=[dict(r) for r in db.execute('select * from groups order by cat')]
    # Old clients omit view and continue to receive only song rows.
    offset=limit*page
    folders=[]
    if view=='tree':
        if not cat:
            counts=dict(db.execute('select cat,count(*)'+base+' group by cat',args))
            folders=[dict(folder=True,cat=g['cat'],path='',title=g['title'],count=counts[g['cat']])
                     for g in groups if counts.get(g['cat'])]
            matches=sum(counts.values())
            direct=0
        else:
            children={}
            direct=0
            prefix=folder+'/' if folder else ''
            for sub,count in db.execute('select sub,count(*)'+base+' group by sub',args):
                if sub==folder:
                    direct=count
                else:
                    name=sub[len(prefix):].split('/',1)[0]
                    children[name]=children.get(name,0)+count
            folders=[dict(folder=True,cat=cat,path=prefix+name,title=name,count=children[name])
                     for name in sorted(children,key=norm)]
            matches=direct+sum(children.values())
            base+=' and sub=?'
            args.append(folder)
        total=len(folders)+direct
    elif not tokens and not duration and not tempo and not folder:
        total=matches=sum(r['count'] for r in groups if not cat or r['cat']==cat)
    else:
        total=matches=db.execute('select count(*)'+base,args).fetchone()[0]
    rows=folders[offset:offset+limit]
    result={'groups':groups,'total':total,'items':rows,'page':page,
            'matches':matches,'folderCount':len(folders),'view':view,'folder':folder}
    if offset+limit<=len(folders) or total==len(folders):return result
    song_page=[limit-len(rows),max(0,offset-len(folders))]
    for r in db.execute('select id,cat,sub,title,sec,bpm,tracks,bytes,sha'+base+' order by id limit ? offset ?',args+song_page):
        row=dict(r)
        stamp=str(int(time.time())+600)+'.'+secrets.token_hex(12)
        row['ticket']=stamp+'.'+sign(user,r['id'],stamp)
        rows.append(row)
    return result

class API(BaseHTTPRequestHandler):
    def log_message(self,*args):pass
    def send(self,status,obj):
        raw=isinstance(obj,bytes)
        body=obj if raw else json.dumps(obj,ensure_ascii=False,separators=(',',':')).encode()
        self.send_response(status)
        self.send_header('Content-Type','audio/midi' if raw else 'application/json; charset=utf-8')
        self.send_header('Content-Length',str(len(body)))
        self.send_header('Cache-Control','private, no-store')
        if status==429:self.send_header('Retry-After','60')
        self.end_headers()
        self.wfile.write(body)
    def do_POST(self):
        try:self.handle_request()
        except (BrokenPipeError,ConnectionResetError):pass
        except (ValueError,TypeError,KeyError,AttributeError,RecursionError):self.send(400,{})
        except Exception as ex:
            print('request error',type(ex).__name__,flush=True)
            self.send(503,{})
    def handle_request(self):
        if self.path not in (PREFIX+'browse',PREFIX+'fetch'):return self.send(404,{})
        auth=self.headers.get('Authorization','')
        if not re.fullmatch('Bearer [a-f0-9]{64}',auth):return self.send(401,{})
        user=sha(auth[7:].encode())
        if user not in (ROOT/'devices.sha256').read_text().splitlines():return self.send(403,{})
        if self.headers.get('Transfer-Encoding'):raise ValueError()
        n=integer(int(self.headers.get('Content-Length','0')),2,2048)
        req=json.loads(self.rfile.read(n))
        if not isinstance(req,dict):raise ValueError()
        fetch=self.path==PREFIX+'fetch';ticket=None
        if fetch:
            idx=integer(req['id'],1,999999)
            ticket=req['ticket']
            if not isinstance(ticket,str) or not re.fullmatch(r'[0-9]{10}\.[0-9a-f]{24}\.[0-9a-f]{64}',ticket):return self.send(403,{})
            stamp,mac=ticket.rsplit('.',1)
            if not hmac.compare_digest(sign(user,idx,stamp),mac):return self.send(403,{})
            if int(stamp[:10])<time.time():return self.send(410,{})
        status=allowed(user,self.headers.get('X-Real-IP','local'),fetch,ticket)
        if status!=200:return self.send(status,{})
        root=(ROOT/'current').resolve(strict=True)
        with closing(sqlite3.connect((root/'catalog.db').as_uri()+'?mode=ro&immutable=1',uri=True)) as db:
            db.row_factory=sqlite3.Row
            if not fetch:return self.send(200,browse(db,req,user))
            r=db.execute('select * from songs where id=? and err=0',(idx,)).fetchone()
            if not r:return self.send(404,{})
            with (root/('%04d.pack'%r['part'])).open('rb') as f:
                f.seek(r['off']);data=zlib.decompress(f.read(r['n']))
            if len(data)!=r['bytes'] or sha(data)!=r['sha']:return self.send(503,{})
            self.send(200,data)

if __name__=='__main__':
    with closing(sqlite3.connect(STATE/'limits.db')) as db:
        db.executescript('''create table if not exists usage(at integer,who text,fetch int,ticket text);
        create index if not exists time_idx on usage(at);
        create index if not exists who_idx on usage(who,fetch,at);
        create unique index if not exists once_idx on usage(ticket);''')
    ThreadingHTTPServer(('127.0.0.1',int(os.environ.get('MAOJAM_PORT','18737'))),API).serve_forever()
