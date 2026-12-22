"""Local smoke test: uses a temporary database and does not change your demo data."""
import copy
from http.cookiejar import CookieJar
import json
import tempfile
import threading
import urllib.error
import urllib.request as req
from pathlib import Path
import server

def run():
    with tempfile.TemporaryDirectory() as folder:
        server.DB=Path(folder)/"test.db"
        server.init_db()
        http=server.ThreadingHTTPServer(("127.0.0.1",0),server.Handler)
        threading.Thread(target=http.serve_forever,daemon=True).start()
        base=f"http://127.0.0.1:{http.server_port}"
        def browser():return req.build_opener(req.ProxyHandler({}),req.HTTPCookieProcessor(CookieJar()))
        def call(client,path,method="GET",data=None):
            request=req.Request(base+path,data=json.dumps(data).encode() if data is not None else None,method=method,headers={"Content-Type":"application/json","X-Skyward":"local-app"})
            try:
                with client.open(request) as r:
                    text=r.read();return r.status,json.loads(text) if "application/json" in r.headers["Content-Type"] else text.decode()
            except urllib.error.HTTPError as e:return e.code,json.loads(e.read())
        try:
            anon,user,admin,new=browser(),browser(),browser(),browser()
            assert "Sign in to Skyward" in call(anon,"/")[1]
            assert call(anon,"/api/state")[0]==401
            assert call(user,"/api/login","POST",dict(email="user@skyward.local",password="User@123",role="admin"))[0]==401
            assert call(user,"/api/login","POST",dict(email="user@skyward.local",password="User@123",role="user"))[0]==200
            assert call(user,"/api/admin")[0]==403
            status,d=call(user,"/api/state");assert status==200 and d["state"]["balance"]==210800
            state=d["state"];trip=copy.deepcopy(state["trips"][0]);trip["id"]="NEWTEST01";trip["price"]=34000;trip["seat"]="10A";state["trips"].append(trip);state["balance"]-=34000;state["transactions"].insert(0,dict(date=trip["date"],title="Test booking",amount=-34000))
            code,saved=call(user,"/api/state","PUT",dict(state=state,revision=d["revision"]));assert code==200,(code,saved)
            assert call(admin,"/api/login","POST",dict(email="admin@skyward.local",password="Admin@123",role="admin"))[0]==200
            status,dash=call(admin,"/api/admin");assert status==200
            u=dash["users"][0];assert any(t["id"]=="NEWTEST01" for t in u["trips"])
            assert call(admin,"/api/state")[0]==403
            assert call(admin,"/api/admin/cancel","POST",dict(userId=u["id"],bookingId="NEWTEST01"))[0]==200
            code,after=call(user,"/api/state");assert after["state"]["balance"]==210800 and next(t for t in after["state"]["trips"] if t["id"]=="NEWTEST01")["status"]=="Cancelled"
            assert call(user,"/api/state","PUT",dict(state=state,revision=saved["revision"]))[0]==409
            assert call(new,"/api/register","POST",dict(name="Test Traveller",email="test@skyward.local",password="Test@1234"))[0]==200
            assert call(new,"/api/state")[1]["state"]["trips"]==[]
            assert len(call(admin,"/api/admin")[1]["users"])==2
            assert call(user,"/api/logout","POST",{})[0]==200 and call(user,"/api/state")[0]==401
            print("PASS: authentication, role isolation, registration, persisted INR booking, admin cancellation/refund, stale-write protection, logout.")
        finally:
            http.shutdown();http.server_close()

if __name__=="__main__": run()
