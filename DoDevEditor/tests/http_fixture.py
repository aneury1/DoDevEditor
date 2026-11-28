import http.server, threading, subprocess, sys, tempfile, time
class Handler(http.server.BaseHTTPRequestHandler):
    def do_POST(self):
        data=self.rfile.read(int(self.headers['Content-Length']))
        assert self.headers['X-Test']=='sample'
        if data==b'delayed': time.sleep(2)
        body=b'reply:'+data
        self.send_response(201); self.send_header('Content-Length',str(len(body)));self.end_headers()
        try: self.wfile.write(body)
        except (BrokenPipeError, ConnectionResetError): pass
with http.server.ThreadingHTTPServer(('127.0.0.1',0),Handler) as server, tempfile.TemporaryDirectory() as work:
    thread=threading.Thread(target=server.serve_forever,daemon=True);thread.start()
    try:
        result=subprocess.run([sys.argv[1],sys.argv[2],work,'http://127.0.0.1:'+str(server.server_port)+'/test'],timeout=20)
    finally:server.shutdown();thread.join()
    sys.exit(result.returncode)
