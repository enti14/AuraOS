import base64, sys
from pathlib import Path
image=Path(sys.argv[1]).read_bytes()
assert image and len(image)<=16*1024*1024 and image[0]==0xe9
html='''<!doctype html><html lang="de"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><title>Aura OS Installer</title><style>body{background:#12121b;color:#eee8ff;font:16px system-ui;max-width:680px;margin:60px auto;padding:24px}section{background:#252334;border-radius:28px;padding:24px}button{background:#d0bcff;color:#24163e;border:0;border-radius:30px;padding:16px 24px;font:inherit;cursor:pointer}button:disabled{opacity:.5}progress{width:100%;accent-color:#d0bcff}pre{white-space:pre-wrap;overflow-wrap:anywhere;max-height:300px;overflow:auto}label{display:block;margin:20px 0}</style><h1>Aura OS · Installer</h1><section><h2>SKJES3C28P / ESP32-S3</h2><p>Firmware enthalten. Chrome oder Edge, USB-Datenkabel und Internet erforderlich. Andere serielle Programme schließen.</p><label><input id="ok" type="checkbox"> Ich bestätige das richtige Board und mögliche Überschreibung vorhandener Daten.</label><button id="go">USB verbinden und installieren</button><p id="status">Bereit</p><progress id="progress" max="100" value="0"></progress><pre id="log"></pre></section><script type="module">
const $=id=>document.getElementById(id);
const firmware="__FIRMWARE__";
$("go").onclick=async()=>{
 if(!$("ok").checked){$("status").textContent="Bitte zuerst bestätigen.";return}
 if(!navigator.serial){$("status").textContent="Web Serial nicht verfügbar. Chrome/Edge über HTTPS oder lokal öffnen.";return}
 let transport,loader;
 $("go").disabled=true;
 try{
 const port=await navigator.serial.requestPort();
 const {ESPLoader,Transport}=await import("https://cdn.jsdelivr.net/npm/esptool-js@0.7.1/+esm");
 transport=new Transport(port,true);
 const terminal={clean(){ $("log").textContent=""},write(s){$("log").textContent+=s},writeLine(s){this.write(s+"\\n")}};
 loader=new ESPLoader({transport,baudrate:115200,terminal});
 const chip=await loader.main();
 if(!/ESP32-S3/i.test(chip))throw Error("Falscher Chip: "+chip);
 $("status").textContent="Firmware wird installiert";
 const data=atob(firmware);
 await loader.writeFlash({fileArray:[{data,address:0}],flashSize:"keep",flashMode:"keep",flashFreq:"keep",eraseAll:false,compress:true,reportProgress:(i,w,t)=>{$("progress").value=100*w/t}});
 $("progress").value=100;$("status").textContent="Installation abgeschlossen. Gerät neu starten.";
 }catch(e){$("status").textContent="Fehler: "+e.message}
 finally{if(transport)try{await transport.disconnect()}catch(e){}$("go").disabled=false}
};
</script></html>'''
Path(sys.argv[2]).write_text(html.replace("__FIRMWARE__",base64.b64encode(image).decode("ascii")),encoding="utf-8")
