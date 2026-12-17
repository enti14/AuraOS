#!/usr/bin/env python3
"""Private LAN audio sink: no recording, no Spotify credentials or downloads."""
import argparse, hmac, json, secrets, shutil, subprocess, threading, ipaddress
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

p=argparse.ArgumentParser(description=__doc__)
p.add_argument('--bind',required=True,help='private IPv4 address of this Linux PC')
p.add_argument('--port',type=int,default=8765)
p.add_argument('--key',default=None,help='optional persistent shared key')
a=p.parse_args()
addr=ipaddress.IPv4Address(a.bind)
if not any(addr in ipaddress.IPv4Network(n) for n in ('10.0.0.0/8','172.16.0.0/12','192.168.0.0/16')):p.error('private LAN IPv4 required')
for cmd in ('pactl','parec','playerctl'):
    if not shutil.which(cmd):p.error('missing '+cmd)
key=a.key or secrets.token_urlsafe(24)
if len(key)>128 or not key:p.error('invalid key')
module=subprocess.check_output(['pactl','load-module','module-null-sink','sink_name=aura','sink_properties=device.description=Aura'],text=True).strip()
stream_lock=threading.Lock()
def player(*args):
    try:return subprocess.check_output(['playerctl','--player=spotify',*args],stderr=subprocess.DEVNULL,text=True,timeout=2).strip()
    except (subprocess.SubprocessError,OSError):return ''
class Handler(BaseHTTPRequestHandler):
    def log_message(self,*args):pass
    def reply(self,code,body):
        data=json.dumps(body).encode();self.send_response(code);self.send_header('Content-Type','application/json');self.send_header('Content-Length',str(len(data)));self.end_headers();self.wfile.write(data)
    def do_GET(self):
        if not hmac.compare_digest(self.headers.get('X-Aura-Bridge',''),key):return self.reply(403,{'error':'Forbidden'})
        if self.path=='/status':return self.reply(200,{'title':player('metadata','xesam:title') or 'Spotify','artist':player('metadata','xesam:artist'),'status':player('status')})
        if self.path in ('/play-pause','/next','/previous','/play','/pause'):
            r=subprocess.run(['playerctl','--player=spotify',self.path[1:]],capture_output=True,timeout=3);return self.reply(200 if r.returncode==0 else 503,{'ok':r.returncode==0})
        if self.path!='/audio':return self.reply(404,{'error':'Not found'})
        if not stream_lock.acquire(blocking=False):return self.reply(409,{'error':'One speaker at a time'})
        proc=None
        try:
            proc=subprocess.Popen(['parec','--device=aura.monitor','--raw','--format=s16le','--rate=16000','--channels=1','--latency-msec=100'],stdout=subprocess.PIPE,stderr=subprocess.DEVNULL)
            self.connection.settimeout(4);self.send_response(200);self.send_header('Content-Type','application/octet-stream');self.send_header('Connection','close');self.end_headers()
            while True:
                chunk=proc.stdout.read(1024)
                if not chunk:break
                self.wfile.write(chunk)
        except (OSError,ConnectionError):pass
        finally:
            if proc:
                proc.terminate()
                try:proc.wait(timeout=2)
                except subprocess.TimeoutExpired:proc.kill();proc.wait()
            stream_lock.release()
class Server(ThreadingHTTPServer):daemon_threads=True
try:
    print(f'Aura bridge: http://{a.bind}:{a.port}\nKey: {key}\nChoose the Aura audio output for Spotify in your Linux sound mixer.',flush=True)
    with Server((a.bind,a.port),Handler) as server:server.serve_forever()
except KeyboardInterrupt:pass
finally:subprocess.run(['pactl','unload-module',module],check=False)
