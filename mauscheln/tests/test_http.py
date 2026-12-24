import json, socket, subprocess, time, urllib.request, urllib.parse, urllib.error
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
with socket.socket() as sock:
    sock.bind(('127.0.0.1',0)); PORT=sock.getsockname()[1]
proc=subprocess.Popen([str(ROOT/'build/mauscheln'),'--port',str(PORT)],cwd=ROOT,stdout=subprocess.DEVNULL)
base=f'http://127.0.0.1:{PORT}'
def post(path, params, expected=200):
    req=urllib.request.Request(base+'/api/'+path,data=urllib.parse.urlencode(params).encode(),method='POST')
    try:
        with urllib.request.urlopen(req,timeout=4) as res:
            assert res.status==expected; return json.load(res)
    except urllib.error.HTTPError as ex:
        assert expected==ex.code,(ex.code,ex.read()); return json.load(ex)
try:
    for _ in range(50):
        try:
            with urllib.request.urlopen(base,timeout=1) as r: assert b'15 Owe' in r.read(); break
        except OSError: time.sleep(.05)
    host=post('create',dict(n=4,difficulty=0,local=0,humans=1,name0='Host'))
    guest=post('join',dict(code=host['code'],name0='Guest'))
    assert host['seat']==0 and guest['seat']==1
    assert host['token']!=guest['token']
    post('start',guest,400)
    hs=post('start',host);gs=post('state',guest)
    assert len(hs['hand'])==len(gs['hand'])==4 and set(hs['hand']).isdisjoint(gs['hand'])
    assert post('state',dict(guest,seat=0))['hand']==gs['hand']
    post('state',dict(guest,token='bad'),403)
    post('action',dict(host,action=5,arg=50),400)
    # Active player is guest first; host cannot play on their behalf.
    post('action',dict(host,action=1,arg=0),400)
    gs=post('action',dict(guest,action=1,arg=0));assert gs['phase']=='join'
    # Poll bot turns until the host is asked whether to join.
    deadline=time.monotonic()+12
    while gs['turn']!=0 and time.monotonic()<deadline:
        time.sleep(.6);gs=post('state',guest)
    assert gs['turn']==0
    hs=post('action',dict(host,action=2,arg=0));assert hs['phase']=='exchange'
    # Two hot-seat players have independent hands.
    local=post('create',dict(n=6,difficulty=1,local=1,humans=2,name0='A',name1='B'))
    a=post('state',local);b=post('state',dict(local,seat=1));assert len(a['hand'])==len(b['hand'])==4 and set(a['hand']).isdisjoint(b['hand'])
    post('state',dict(local,seat=2),400)
    print('HTTP, lobby, turn validation, hot-seat and private hand tests passed.')
finally:
    proc.terminate();proc.wait(timeout=5)
