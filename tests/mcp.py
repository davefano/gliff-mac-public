"""The MCP subprocess cannot start a session, run shell commands or change settings."""
import json, signal, subprocess as sp, sys
signal.alarm(25)
exe=sys.argv[1] if len(sys.argv)>1 else '.build/Gliff Mac.app/Contents/MacOS/GliffMac'
version=sp.check_output([exe,'--version'],text=True).strip()
assert version=='0.9.1-dev.1'
assert sp.run([exe,'doctor','--bad']).returncode==64
p=sp.Popen([exe,'mcp'],stdin=sp.PIPE,stdout=sp.PIPE,text=True)
def request(i,method,params):
    msg={'jsonrpc':'2.0','method':method,'params':params}
    if i is not None: msg['id']=i
    p.stdin.write(json.dumps(msg)+'\n');p.stdin.flush()
    if i is None:return
    reply=json.loads(p.stdout.readline());assert reply['id']==i
    return reply
try:
    info=request(1,'initialize',{'protocolVersion':'2025-11-25','clientInfo':{'name':'test','version':'1'},'capabilities':{}})['result']
    assert info['serverInfo']['version']==version
    request(None,'notifications/initialized',{})
    tools=request(2,'tools/list',{})['result']['tools']
    assert {t['name'] for t in tools}=={'status','doctor','permissions','devices','performance'}
    for i,t in enumerate(tools,3):
        assert t['annotations']['readOnlyHint'] and not t['annotations']['openWorldHint']
        reply=request(i,'tools/call',{'name':t['name'],'arguments':{}})['result']
        data=reply['structuredContent'];assert data==json.loads(reply['content'][0]['text'])
        assert type(data['running'])==bool and data['version']==version
        local=json.loads(sp.check_output([exe,t['name'],'--json']))
        assert local.keys()==data.keys()
        if t['name']=='doctor':assert type(data['ready_for_control'])==bool
        if t['name']=='devices':assert all(set(d)=={'name','paused'} for d in data['devices'] or [])
    for i,name in enumerate(['setup','pair','control','shell','clipboard','status'],11):
        reply=request(i,'tools/call',{'name':name,'arguments':{'command':'ignored'}})
        assert 'error' in reply or reply['result']['isError']
    assert 'result' in request(20,'ping',{})
    p.stdin.close();assert p.wait(timeout=5)==0
    print('MCP handshake, five structured read-only tools, CLI parity, refusal and EOF passed')
finally:
    if p.poll() is None:p.kill();p.wait()
