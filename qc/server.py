"""Local gameplay QC portal. Results are stored only on this computer."""
from pathlib import Path
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from urllib.parse import urlparse, parse_qs
import argparse, json, sqlite3, datetime, sys
from contextlib import contextmanager

ROOT = Path(__file__).resolve().parent
sys.path.insert(0, str(ROOT.parent))
from trainer_version import project_version

CASES = json.loads((ROOT / 'cases.json').read_text())
CASE_IDS = {c['id'] for c in CASES}
REGIONS = {'RUUE01', 'RUUE01_01', 'RUUP01', 'RUUP01_01', 'RUUJ01_01', 'RUUJ01_02', 'RUUK01_01'}
STATUS = {'untested', 'pass', 'fail', 'blocked'}
DB = ROOT / 'data' / 'qc.sqlite3'

@contextmanager
def connect():
    db = sqlite3.connect(DB)
    db.row_factory = sqlite3.Row
    db.execute('PRAGMA foreign_keys=ON')
    try:
        with db:
            yield db
    finally:
        db.close()

def init_db():
    DB.parent.mkdir(parents=True, exist_ok=True)
    with connect() as d:
        d.executescript('''CREATE TABLE IF NOT EXISTS sessions(id INTEGER PRIMARY KEY, version TEXT NOT NULL, build TEXT NOT NULL, region TEXT NOT NULL, platform TEXT NOT NULL, tester TEXT NOT NULL, created TEXT NOT NULL);
CREATE TABLE IF NOT EXISTS results(session_id INTEGER REFERENCES sessions(id) ON DELETE CASCADE, case_id TEXT NOT NULL, status TEXT NOT NULL, expected TEXT NOT NULL, actual TEXT NOT NULL, repro TEXT NOT NULL, PRIMARY KEY(session_id,case_id));''')

def clean(value,limit):
    if not isinstance(value,str) or len(value)>limit:
        raise ValueError('Invalid text field')
    return value.strip()

def save(payload):
    meta = payload['meta']
    results = payload['results']
    if meta['region'] not in REGIONS or not isinstance(results,list) or len(results)>len(CASES):
        raise ValueError('Invalid region or result list')
    fields = [clean(meta.get(k, ''), 120) for k in ('version', 'build', 'region', 'platform', 'tester')]
    if not all(fields[i] for i in (0,1,2,3)):
        raise ValueError('Version, build, region and platform are required')
    rows = []
    seen = set()
    for r in results:
        i = r['id']
        s = r['status']
        if i not in CASE_IDS or i in seen or s not in STATUS:
            raise ValueError('Invalid case or status')
        seen.add(i)
        rows.append((i, s, *(clean(r.get(k, ''), 4000) for k in ('expected', 'actual', 'repro'))))
    with connect() as d:
        cur = d.execute('INSERT INTO sessions(version,build,region,platform,tester,created) VALUES(?,?,?,?,?,?)', (*fields, datetime.datetime.now(datetime.timezone.utc).isoformat()))
        d.executemany('INSERT INTO results VALUES(?,?,?,?,?,?)', [(cur.lastrowid, *r) for r in rows])
        return cur.lastrowid

class Handler(BaseHTTPRequestHandler):
    def send_data(self,status,data,ctype):
        self.send_response(status)
        self.send_header('Content-Type', ctype)
        self.send_header('Content-Length', str(len(data)))
        self.send_header('Cache-Control', 'no-store')
        self.send_header('X-Content-Type-Options', 'nosniff')
        self.send_header('Content-Security-Policy', "default-src 'self'; style-src 'self' 'unsafe-inline'; script-src 'self'; connect-src 'self'; object-src 'none'; frame-ancestors 'none'")
        self.end_headers()
        self.wfile.write(data)
    def json(self,status,obj):
        self.send_data(status, json.dumps(obj, ensure_ascii=False).encode(), 'application/json; charset=utf-8')
    def do_GET(self):
        u = urlparse(self.path)
        if u.path in ('/','/index.html','/app.js','/style.css'):
            f = {'/': 'index.html', '/index.html': 'index.html', '/app.js': 'app.js', '/style.css': 'style.css'}[u.path]
            ctype = {'html': 'text/html', 'js': 'text/javascript', 'css': 'text/css'}[f.rsplit('.', 1)[1]]
            self.send_data(200, (ROOT / f).read_bytes(), ctype + '; charset=utf-8')
            return
        if u.path=='/api/cases':
            self.json(200, {'cases': CASES, 'version': project_version(ROOT.parent)})
            return
        if u.path=='/api/sessions':
            with connect() as d:
                rows = [dict(x) for x in d.execute('SELECT s.*, COUNT(CASE WHEN r.status="pass" THEN 1 END) AS passed, COUNT(CASE WHEN r.status="fail" THEN 1 END) AS failed, COUNT(CASE WHEN r.status="blocked" THEN 1 END) AS blocked FROM sessions s LEFT JOIN results r ON s.id=r.session_id GROUP BY s.id ORDER BY s.id DESC LIMIT 200')]
            self.json(200, rows)
            return
        if u.path=='/api/session':
            try:
                i = int(parse_qs(u.query).get('id', [''])[0])
            except ValueError:
                self.json(400, {'error': 'Invalid session'})
                return
            with connect() as d:
                m = d.execute('SELECT * FROM sessions WHERE id=?', (i,)).fetchone()
                r = [dict(x) for x in d.execute('SELECT case_id AS id,status,expected,actual,repro FROM results WHERE session_id=?', (i,))]
            if m is None:
                self.json(404, {'error': 'Session not found'})
            else:
                self.json(200, {'meta': dict(m), 'results': r})
            return
        self.json(404, {'error': 'Not found'})
    def do_POST(self):
        if self.path!='/api/sessions':
            self.json(404, {'error': 'Not found'})
            return
        # Browser requests must be same-origin JSON, never arbitrary form submissions.
        origin = self.headers.get('Origin')
        host = self.headers.get('Host', '')
        if origin and origin!='http://'+host:
            self.json(403, {'error': 'Local origin required'})
            return
        try:
            n = int(self.headers.get('Content-Length', '0'))
            if n<=0 or n>1024*1024 or self.headers.get('Content-Type','').split(';')[0]!='application/json':
                raise ValueError('Expected a small JSON request')
            payload = json.loads(self.rfile.read(n))
            i = save(payload)
            self.json(201, {'id': i})
        except (ValueError,KeyError,TypeError,json.JSONDecodeError) as e:
            self.json(400, {'error': str(e)})

def main():
    global DB
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--port', type=int, default=8765)
    p.add_argument('--database', type=Path, default=DB)
    a = p.parse_args()
    DB = a.database
    init_db()
    server = ThreadingHTTPServer(('127.0.0.1', a.port), Handler)
    print(f'ACCF Trainer QC: http://127.0.0.1:{a.port}/', flush=True)
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        pass
    finally:
        server.server_close()
if __name__=='__main__':
    main()
