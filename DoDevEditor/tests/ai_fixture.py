import http.server, threading, subprocess, sys, tempfile, json, time
from pathlib import Path
class Handler(http.server.BaseHTTPRequestHandler):
    def respond(self, obj, status=200):
        data=json.dumps(obj).encode(); self.send_response(status);self.send_header('Content-Length',str(len(data))); self.end_headers()
        try: self.wfile.write(data)
        except (BrokenPipeError, ConnectionResetError): pass
    def do_GET(self):
        assert self.path=='/llama/v1/models' and not self.headers.get('Authorization')
        self.respond({'data':[{'id':'fixture-model'}]})
    def do_POST(self):
        raw=self.rfile.read(int(self.headers['Content-Length'])); data=json.loads(raw)
        assert data['temperature']==0.7 and data['stream'] is False
        assert data['messages'][0]=={'role':'system','content':'You are a helpful assistant.'}
        name=data['messages'][-1]['content']
        if self.path=='/llama/v1/chat/completions':
            assert 'model' not in data and data['max_tokens']==256 and 'max_completion_tokens' not in data
            assert not self.headers.get('Authorization') and name=='hello' and len(data['messages'])==2
            answer='local reply'
        else:
            assert self.path=='/custom/v1/chat/completions'
            assert data['model']=='custom-model' and data['max_completion_tokens']==256 and 'max_tokens' not in data
            assert self.headers['Authorization']=='Bearer fixture-secret'
            assert name in ('second','fail','cancel')
            if name=='second': assert len(data['messages'])==2
            else: assert len(data['messages'])==4 and data['messages'][2]['content']=='remote reply'
            answer='remote reply'
        (Path(work)/(name+'.body')).write_bytes(raw)
        (Path(work)/(name+'.received')).touch()
        if name in ('hello','cancel'):
            deadline=time.monotonic()+10
            while not (Path(work)/(name+'.release')).exists() and time.monotonic()<deadline: time.sleep(.02)
        if name=='fail': self.respond({'error':{'message':'fixture-secret'}},429)
        else: self.respond({'choices':[{'message':{'content':answer}}]})
with http.server.ThreadingHTTPServer(('127.0.0.1',0),Handler) as server, tempfile.TemporaryDirectory() as work:
    thread=threading.Thread(target=server.serve_forever,daemon=True);thread.start()
    try: result=subprocess.run([sys.argv[1],sys.argv[2],work,'http://127.0.0.1:'+str(server.server_port)],timeout=30)
    finally:server.shutdown();thread.join()
    sys.exit(result.returncode)
