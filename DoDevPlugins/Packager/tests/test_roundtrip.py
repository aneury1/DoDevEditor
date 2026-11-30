"""Exercise ZIP interoperability and HTTP upload with a loopback server."""
import base64, io, pathlib, subprocess, sys, threading, zipfile
from http.server import BaseHTTPRequestHandler, HTTPServer
from email.parser import BytesParser
from email.policy import default
exe, base = sys.argv[1:3]
base = pathlib.Path(base)
received = []
class Handler(BaseHTTPRequestHandler):
    def do_POST(self):
        data = self.rfile.read(int(self.headers['Content-Length']))
        ct = self.headers['Content-Type']
        if ct.startswith('multipart/form-data'):
            msg = BytesParser(policy=default).parsebytes(b'Content-Type: '+ct.encode()+b'\r\n\r\n'+data)
            parts = list(msg.iter_parts()); assert len(parts)==1
            assert parts[0].get_param('name',header='content-disposition')=='file'
            data=parts[0].get_payload(decode=True)
        else:
            assert ct=='application/zip'
        received.append(data)
        self.send_response(201); self.end_headers(); self.wfile.write(b'{"ok":true}')
    def log_message(self,*args): pass
server=HTTPServer(('127.0.0.1',0),Handler)
thread=threading.Thread(target=server.serve_forever,daemon=True);thread.start()
try:
    url=f'http://127.0.0.1:{server.server_port}/upload'
    for i,extra in enumerate([[],['multipart']]):
        fixture=base/str(i)
        subprocess.run([exe,str(fixture),url,*extra],check=True)
        whole=(fixture/'whole.zip').read_bytes()
        assert received[-1]==whole
        assert base64.b64decode((fixture/'encoded.txt').read_text()[10:],validate=True)==whole
        with zipfile.ZipFile(io.BytesIO(whole)) as z:
            assert z.testzip() is None
            assert z.read('project/a.txt')==b'hello'
            assert z.read('project/sub/b.txt')==b'b'*500
            assert 'project/empty/' in z.namelist()
        with zipfile.ZipFile(fixture/'selected.zip') as z:
            assert z.testzip() is None
            assert set(z.namelist())=={'sub/','sub/b.txt'}
finally:
    server.shutdown();thread.join();server.server_close()
print('ZIP, Base64 QR and both HTTP upload modes verified')
