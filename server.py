"""Skyward local flight dashboard server. Python 3.10+, standard library only."""
import argparse
import datetime as dt
import hashlib
import hmac
import json
import mimetypes
import re
import secrets
import sqlite3
import time
import webbrowser
from http.cookies import SimpleCookie
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from urllib.parse import urlsplit

ROOT = Path(__file__).resolve().parent
DIST = ROOT / "dist"
DB = ROOT / "skyward.db"
SESSION_SECONDS = 12 * 60 * 60
AIRPORTS = set("JFK LHR SFO CDG DXB SIN HND BLR DEL BOM LAX AMS SYD FCO YYZ HKG".split())
def date(days=0):
    return (dt.date.today() + dt.timedelta(days=days)).isoformat()
def database():
    conn = sqlite3.connect(DB, timeout=10)
    conn.row_factory = sqlite3.Row
    return conn
def password_hash(password, salt=None):
    salt = salt or secrets.token_hex(16)
    digest = hashlib.pbkdf2_hmac("sha256", password.encode(), bytes.fromhex(salt), 240000).hex()
    return salt + ":" + digest
def check_password(password, encoded):
    try:
        salt = encoded.split(":")[0]
        return hmac.compare_digest(password_hash(password, salt), encoded)
    except (ValueError, TypeError):
        return False
def sample_state(name, email, seeded=False):
    result = dict(name=name, email=email, theme="light", accent="#3559de",
        balance=210800 if seeded else 200000, notifications=True, trips=[], alerts=[], transactions=[])
    if seeded:
        for id_, origin, destination, days, airline, flight, depart, arrive, duration, seat, price in [
            ("SW8N42","JFK","LHR",6,"British Airways","BA 178","18:40","06:50","7h 10m","12A",52700),
            ("SW4R17","LHR","CDG",11,"Air France","AF 1081","09:25","11:45","1h 20m","8C",12325),
            ("SW2T93","CDG","JFK",18,"Delta","DL 265","13:15","15:50","8h 35m","14D",48875)]:
            result["trips"].append(dict(id=id_, from_=origin, to=destination, date=date(days), airline=airline,
                flight=flight,time=depart,arrival=arrive,duration=duration,seat=seat,cabin="Economy",travellers=1,
                price=price,status="Confirmed"))
            result["trips"][-1]["from"] = result["trips"][-1].pop("from_")
        result["alerts"] = [dict(id="A1", **{"from":"JFK","to":"HND"},date=date(40),price=71825,target=68000),
                            dict(id="A2", **{"from":"JFK","to":"SFO"},date=date(24),price=22865,target=25500)]
        result["transactions"] = [
            dict(date=date(-2), title="British Airways · JFK–LHR",amount=-52700),
            dict(date=date(-4), title="Demo wallet top-up",amount=127500),
            dict(date=date(-10), title="Air France · LHR–CDG",amount=-12325),
            dict(date=date(-19), title="Delta · CDG–JFK",amount=-48875)]
    else:
        result["transactions"] = [dict(date=date(),title="Initial demo wallet credit",amount=200000)]
    return result
def init_db():
    with database() as conn:
        conn.executescript("""
        CREATE TABLE IF NOT EXISTS accounts(
          id INTEGER PRIMARY KEY, email TEXT NOT NULL UNIQUE COLLATE NOCASE,
          name TEXT NOT NULL, password_hash TEXT NOT NULL, role TEXT NOT NULL CHECK(role IN ('user','admin')),
          state_json TEXT, revision INTEGER NOT NULL DEFAULT 0, created TEXT NOT NULL
        );
        CREATE TABLE IF NOT EXISTS sessions(
          token TEXT PRIMARY KEY, account_id INTEGER NOT NULL REFERENCES accounts(id), expires INTEGER NOT NULL
        );
        """)
        for email, name, password, role in [
            ("user@skyward.local","Alex Rivera","User@123","user"),
            ("admin@skyward.local","Skyward Admin","Admin@123","admin")]:
            if not conn.execute("SELECT 1 FROM accounts WHERE email=?", (email,)).fetchone():
                conn.execute("INSERT INTO accounts(email,name,password_hash,role,state_json,created) VALUES(?,?,?,?,?,?)",
                    (email,name,password_hash(password),role,json.dumps(sample_state(name,email,True),ensure_ascii=False) if role=="user" else None,date()))
        conn.execute("DELETE FROM sessions WHERE expires<=?", (int(time.time()),))

def validate_state(value):
    """Validate browser-supplied demo data; do not accept permission or account changes."""
    if not isinstance(value,dict):
        raise ValueError("Invalid workspace data.")
    permitted = {"name","email","theme","accent","balance","notifications","trips","alerts","transactions"}
    if not permitted.issubset(value):
        raise ValueError("Missing workspace fields.")
    data={k:value[k] for k in permitted}
    def textval(v, length=150):
        return isinstance(v,str) and 0 < len(v) <= length and not any(x in v for x in "<>\x00")
    def intmoney(v,negative=False):
        return type(v) is int and (-100000000 if negative else 0)<=v<=100000000
    def valid_date(v):
        try: return isinstance(v,str) and len(v)==10 and dt.date.fromisoformat(v) is not None
        except ValueError: return False
    if not textval(data["name"],80) or not textval(data["email"],150):
        raise ValueError("Invalid profile.")
    if data["theme"] not in ("light","dark") or not isinstance(data["accent"],str) or not re.fullmatch(r"#[0-9a-fA-F]{6}",data["accent"]):
        raise ValueError("Invalid appearance.")
    if type(data["notifications"]) is not bool or not intmoney(data["balance"]):
        raise ValueError("Invalid wallet data.")
    for field,limit in [("trips",1000),("alerts",1000),("transactions",3000)]:
        if not isinstance(data[field],list) or len(data[field])>limit or not all(isinstance(x,dict) for x in data[field]):
            raise ValueError("Invalid " + field)
    identifiers=set()
    for t in data["trips"]:
        if not all(textval(t.get(k),100) for k in ("id","airline","flight","time","seat","cabin")) or t.get("from") not in AIRPORTS or t.get("to") not in AIRPORTS or t.get("from")==t.get("to") or not valid_date(t.get("date")) or not intmoney(t.get("price")) or t.get("status") not in ("Confirmed","Cancelled") or type(t.get("travellers")) is not int or not 1<=t["travellers"]<=4:
            raise ValueError("Invalid booking.")
        if not re.fullmatch(r"[A-Z0-9]{3,32}",t["id"]) or t["id"] in identifiers: raise ValueError("Invalid booking reference.")
        identifiers.add(t["id"])
        if not re.fullmatch(r"[0-9]{1,2}[A-D](, [0-9]{1,2}[A-D]){0,3}",t["seat"]): raise ValueError("Invalid seat.")
        if t.get("returnDate") and not valid_date(t["returnDate"]): raise ValueError("Invalid return date.")
        if t["cabin"] not in ("Economy","Business","First"): raise ValueError("Invalid cabin.")
        if not re.fullmatch(r"\d{2}:\d{2}",t["time"]): raise ValueError("Invalid time.")
    for a in data["alerts"]:
        if not textval(a.get("id"),32) or not re.fullmatch(r"[A-Z0-9]+",a["id"]) or a.get("from") not in AIRPORTS or a.get("to") not in AIRPORTS or not valid_date(a.get("date")) or not intmoney(a.get("price")) or not intmoney(a.get("target")): raise ValueError("Invalid alert.")
    for t in data["transactions"]:
        if not textval(t.get("title"),180) or not valid_date(t.get("date")) or not intmoney(t.get("amount"),True): raise ValueError("Invalid transaction.")
    return data

class Handler(BaseHTTPRequestHandler):
    server_version = "SkywardLocal/1.0"
    def send_headers(self, status, content_type, length, cookie=None, location=None):
        self.send_response(status)
        self.send_header("Content-Type",content_type)
        self.send_header("Content-Length",str(length))
        self.send_header("Cache-Control","no-store")
        self.send_header("X-Content-Type-Options","nosniff")
        self.send_header("X-Frame-Options","DENY")
        self.send_header("Referrer-Policy","no-referrer")
        self.send_header("Content-Security-Policy","default-src 'self'; script-src 'self'; style-src 'self' 'unsafe-inline'; img-src 'self' data:; connect-src 'self'; frame-ancestors 'none'; base-uri 'self'; form-action 'self'")
        if cookie: self.send_header("Set-Cookie",cookie)
        if location: self.send_header("Location",location)
        self.end_headers()
    def respond(self, payload, status=200, cookie=None):
        b=json.dumps(payload,ensure_ascii=False).encode()
        self.send_headers(status,"application/json; charset=utf-8",len(b),cookie)
        self.wfile.write(b)
    def redirect(self,path):
        self.send_headers(302,"text/plain",0,location=path)
    def token(self):
        try:
            c=SimpleCookie(self.headers.get("Cookie",""));return c["skyward_session"].value if "skyward_session" in c else ""
        except Exception: return ""
    def account(self):
        token=self.token()
        if not token: return None
        with database() as c:
            return c.execute("SELECT a.* FROM accounts a JOIN sessions s ON s.account_id=a.id WHERE s.token=? AND s.expires>?",(token,int(time.time()))).fetchone()
    def body(self):
        try:
            n=int(self.headers.get("Content-Length","0"))
            if n>1500000 or n<1: raise ValueError("Invalid request size.")
            value=json.loads(self.rfile.read(n))
            if not isinstance(value,dict): raise ValueError("Invalid request.")
            return value
        except (ValueError,json.JSONDecodeError): raise ValueError("Invalid request data.")
    def require(self,role=None):
        a=self.account()
        if not a: self.respond({"error":"Please log in."},401);return None
        if role and a["role"]!=role: self.respond({"error":"Access denied."},403);return None
        return a
    def csrf(self):
        # Browser-originated mutations must be JSON requests with the local app header.
        origin=self.headers.get("Origin")
        expected=f"http://{self.headers.get('Host')}"
        if self.headers.get("X-Skyward")!="local-app" or (origin and origin!=expected):
            self.respond({"error":"Request origin not allowed."},403);return False
        return True
    def serve_file(self,name):
        f=DIST/name
        if not f.is_file(): return self.respond({"error":"Not found."},404)
        content=f.read_bytes()
        self.send_headers(200,mimetypes.guess_type(f.name)[0] or "application/octet-stream",len(content))
        self.wfile.write(content)
    def do_GET(self):
        path=urlsplit(self.path).path
        if path=="/api/me":
            a=self.require()
            if a: self.respond(dict(id=a["id"],name=a["name"],email=a["email"],role=a["role"]))
            return
        if path=="/api/state":
            a=self.require("user")
            if a: self.respond(dict(state=json.loads(a["state_json"]),revision=a["revision"],loginEmail=a["email"]))
            return
        if path=="/api/admin":
            if not self.require("admin"): return
            with database() as c:
                users=[]
                for a in c.execute("SELECT id,email,name,state_json,created FROM accounts WHERE role='user' ORDER BY id"):
                    s=json.loads(a["state_json"])
                    users.append(dict(id=a["id"],email=a["email"],name=s["name"],created=a["created"],balance=s["balance"],trips=s["trips"],transactions=s["transactions"],alerts_count=len(s["alerts"])))
            return self.respond(dict(users=users))
        if path in ("/","/index.html","/admin","/admin.html","/login","/login.html"):
            a=self.account()
            if path.startswith("/login"):
                if a: return self.redirect("/admin" if a["role"]=="admin" else "/")
                return self.serve_file("login.html")
            if not a: return self.redirect("/login")
            if path.startswith("/admin"):
                if a["role"]!="admin": return self.redirect("/")
                return self.serve_file("admin.html")
            if a["role"]=="admin": return self.redirect("/admin")
            return self.serve_file("index.html")
        if path in ("/style.css","/auth.css","/app.js","/login.js","/admin.js"):
            return self.serve_file(path[1:])
        self.respond({"error":"Not found."},404)
    def session(self,account_id,role):
        token=secrets.token_urlsafe(32)
        with database() as c:
            if self.token(): c.execute("DELETE FROM sessions WHERE token=?",(self.token(),))
            c.execute("INSERT INTO sessions(token,account_id,expires) VALUES(?,?,?)",(token,account_id,int(time.time())+SESSION_SECONDS))
        return self.respond({"role":role,"redirect":"/admin" if role=="admin" else "/"},cookie=f"skyward_session={token}; Path=/; HttpOnly; SameSite=Strict; Max-Age={SESSION_SECONDS}")
    def do_POST(self):
        if not self.csrf(): return
        path=urlsplit(self.path).path
        try:
            if path=="/api/logout":
                with database() as c: c.execute("DELETE FROM sessions WHERE token=?",(self.token(),))
                return self.respond({"ok":True},cookie="skyward_session=; Path=/; HttpOnly; SameSite=Strict; Max-Age=0")
            body=self.body()
            if path=="/api/login":
                email=str(body.get("email","")).strip().lower();password=body.get("password");role=body.get("role")
                if not isinstance(password,str) or len(password)>200 or role not in ("user","admin"): return self.respond({"error":"Invalid login details."},400)
                with database() as c: a=c.execute("SELECT * FROM accounts WHERE email=?",(email,)).fetchone()
                if not a or a["role"]!=role or not check_password(password,a["password_hash"]): return self.respond({"error":"Incorrect email, password, or portal."},401)
                return self.session(a["id"],role)
            if path=="/api/register":
                name=str(body.get("name","")).strip();email=str(body.get("email","")).strip().lower();password=body.get("password")
                if not 1<=len(name)<=80 or any(ch in name for ch in "<>") or not re.fullmatch(r"[^\s@<>]+@[^\s@<>]+\.[^\s@<>]+",email) or len(email)>150 or not isinstance(password,str) or not 8<=len(password)<=200:
                    return self.respond({"error":"Enter a valid name, email, and password of at least 8 characters."},400)
                try:
                    with database() as c:
                        cur=c.execute("INSERT INTO accounts(email,name,password_hash,role,state_json,created) VALUES(?,?,?,?,?,?)",(email,name,password_hash(password),"user",json.dumps(sample_state(name,email),ensure_ascii=False),date()))
                        account_id=cur.lastrowid
                except sqlite3.IntegrityError: return self.respond({"error":"That email is already registered."},409)
                return self.session(account_id,"user")
            if path=="/api/admin/cancel":
                if not self.require("admin"): return
                uid=body.get("userId");bid=body.get("bookingId")
                with database() as c:
                    c.execute("BEGIN IMMEDIATE")
                    a=c.execute("SELECT state_json FROM accounts WHERE id=? AND role='user'",(uid,)).fetchone()
                    if not a: return self.respond({"error":"User not found."},404)
                    data=json.loads(a["state_json"])
                    t=next((t for t in data["trips"] if t["id"]==bid),None)
                    if not t or t["status"]!="Confirmed": return self.respond({"error":"Booking is no longer confirmed."},409)
                    t["status"]="Cancelled"
                    data["balance"]+=t["price"];data["transactions"].insert(0,dict(date=date(),title="Admin refund · "+t["flight"],amount=t["price"]))
                    c.execute("UPDATE accounts SET state_json=?,revision=revision+1 WHERE id=?",(json.dumps(data,ensure_ascii=False),uid))
                return self.respond({"ok":True})
            return self.respond({"error":"Not found."},404)
        except ValueError as ex: self.respond({"error":str(ex)},400)
        except (sqlite3.Error,TypeError): self.respond({"error":"Request could not be completed."},500)
    def do_PUT(self):
        if not self.csrf(): return
        if urlsplit(self.path).path!="/api/state": return self.respond({"error":"Not found."},404)
        a=self.require("user")
        if not a: return
        try:
            body=self.body();data=validate_state(body.get("state"))
            revision=body.get("revision")
            if type(revision) is not int: raise ValueError("Missing revision.")
            with database() as c:
                updated=c.execute("UPDATE accounts SET state_json=?,name=?,revision=revision+1 WHERE id=? AND revision=?",(json.dumps(data,ensure_ascii=False),data["name"],a["id"],revision))
                if updated.rowcount!=1: return self.respond({"error":"Workspace was updated elsewhere. Reloading latest data."},409)
            return self.respond({"revision":revision+1})
        except ValueError as ex: return self.respond({"error":str(ex)},400)
        except sqlite3.Error: return self.respond({"error":"Could not save workspace."},500)

if __name__=="__main__":
    parser=argparse.ArgumentParser(description="Skyward local demo")
    parser.add_argument("--port",type=int,default=8000)
    parser.add_argument("--open",action="store_true",help="open your browser")
    args=parser.parse_args()
    init_db()
    try: server=ThreadingHTTPServer(("127.0.0.1",args.port),Handler)
    except OSError: raise SystemExit(f"Port {args.port} is in use. Try: python server.py --port 8001")
    url=f"http://127.0.0.1:{args.port}"
    print(f"Skyward is running at {url}\nUser: user@skyward.local / User@123\nAdmin: admin@skyward.local / Admin@123\nPress Ctrl+C to stop.",flush=True)
    if args.open: webbrowser.open(url)
    try: server.serve_forever()
    except KeyboardInterrupt: print("\nSkyward stopped.")
    finally: server.server_close()
