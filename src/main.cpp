#include <Arduino.h>
#include <SPI.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ILI9341.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <WebServer.h>
#include <Preferences.h>
#include <LittleFS.h>
#include <Adafruit_NeoPixel.h>
#include <ArduinoJson.h>
#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEScan.h>
#include <qrcode.h>
#include <atomic>
#include <freertos/queue.h>
#include <freertos/semphr.h>
#include <time.h>
#include "roots.h"
#include "audio.h"
#include "music.h"
#include "bridge.h"
#include "webui.h"
SemaphoreHandle_t wireLock, stateLock;
std::atomic<bool> cancelJob(false), busy(false);
std::atomic<int> volume(40), meter(0);
Adafruit_ILI9341 lcd(10,46,-1);WebServer web(80);Preferences prefs;
struct Config {String provider="OpenRouter",model="google/gemini-2.5-flash",key,speech="OpenRouter",speechKey,stt="openai/whisper-large-v3-turbo",tts="google/gemini-2.5-flash-tts",voice="Zephyr",defaultCity="Salzburg"; bool wake=false; int threshold=300;};Config cfg;
struct State {String activity="Bereit",question,answer="Tippe auf Sprechen oder scanne den QR-Code.",weather,nowplaying,site,devices;uint32_t rev=0;};State state;
struct Job {String type,text;Config conf;};Job pending;
String token,apPass,ssid,pass,siteId;bool fsOK=false,bleOn=false,bleInit=false,apOn=false,flipX=false,flipY=false;int rotation=0,page=0;uint32_t lastDraw=0,lastRev=0;bool redraw=true,wasConnected=false;TaskHandle_t workerHandle=nullptr;BLECharacteristic *bleStatus=nullptr;
static void mutate(String State::*field,const String&v){xSemaphoreTake(stateLock,portMAX_DELAY);state.*field=v;state.rev++;xSemaphoreGive(stateLock);}
static State snapshot(){xSemaphoreTake(stateLock,portMAX_DELAY);State s=state;xSemaphoreGive(stateLock);return s;}
static void status(const String&s){mutate(&State::activity,s);}static void answer(const String&s){mutate(&State::answer,s);}
static String randomHex(int bytes){String s;const char*h="0123456789abcdef";while(bytes--){uint8_t v=esp_random();s+=h[v>>4];s+=h[v&15];}return s;}
static String ip(){return (WiFi.status()==WL_CONNECTED?WiFi.localIP():WiFi.softAPIP()).toString();}
static String panelURL(){return "http://"+ip()+"/?k="+token;}
static String siteURL(){return siteId.length()?"http://"+ip()+"/s/"+siteId:"";}
static String ascii(String s){s.replace("ä","ae");s.replace("ö","oe");s.replace("ü","ue");s.replace("Ä","Ae");s.replace("Ö","Oe");s.replace("Ü","Ue");s.replace("ß","ss");s.replace("°"," deg");for(unsigned i=0;i<s.length();i++)if((uint8_t)s[i]>=128)s.setCharAt(i,' ');return s;}
static String urlencode(const String&s){String o;const char*h="0123456789ABCDEF";for(unsigned i=0;i<s.length();i++){unsigned char c=s[i];if(isalnum(c)&&c<128||c=='-'||c=='_'||c=='.')o+=(char)c;else{o+='%';o+=h[c>>4];o+=h[c&15];}}return o;}
// All cloud requests use TLS with a CA set; no insecure fallback.
class Cloud {public:WiFiClientSecure client;HTTPClient http;bool begin(String url){if(!url.startsWith("https://")||WiFi.status()!=WL_CONNECTED||time(nullptr)<1700000000)return false;client.setCACert(ROOTS);http.setTimeout(30000);http.setConnectTimeout(12000);return http.begin(client,url);}~Cloud(){http.end();}};
class Buffer:public Stream {public:uint8_t*data;size_t len=0,cap;bool overflow=false;Buffer(size_t cap):cap(cap){data=(uint8_t*)heap_caps_malloc(cap,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);}~Buffer(){free(data);}size_t write(uint8_t b)override{return write(&b,1);}size_t write(const uint8_t*p,size_t n)override{if(!data||cancelJob||n>cap-len){overflow=true;return 0;}memcpy(data+len,p,n);len+=n;return n;}int available()override{return 0;}int read()override{return -1;}int peek()override{return -1;}void flush()override{}};
static String base(const String&p){if(p=="Groq")return "https://api.groq.com/openai/v1";if(p=="Google")return "https://generativelanguage.googleapis.com/v1beta/openai";return "https://openrouter.ai/api/v1";}
static String speechKey(const Config&c){return c.speechKey.length()?c.speechKey:(c.provider==c.speech?c.key:"");}
static bool readJSON(Cloud&c,DynamicJsonDocument&d){Buffer b(65536);int n=c.http.writeToStream(&b);return n>=0&&!b.overflow&&b.data&&!deserializeJson(d,b.data,b.len);}
static String requestError(int code){return "API/Netzwerkfehler ("+String(code)+"). Pruefe WLAN, Uhrzeit, Modell und API-Key.";}
static String chat(const Config&c,const String&text,const String&system,String &error,int limit){if(!c.key.length()||!c.model.length()){error="Chat API-Key und Modell im QR-Webpanel eintragen.";return "";}Cloud cl;if(!cl.begin(base(c.provider)+"/chat/completions")){error="Keine TLS-Verbindung. WLAN und Zeitsynchronisation pruefen.";return "";}cl.http.addHeader("Authorization","Bearer "+c.key);cl.http.addHeader("Content-Type","application/json");DynamicJsonDocument body(12288);body["model"]=c.model;body["max_tokens"]=limit;JsonArray a=body.createNestedArray("messages");JsonObject s=a.createNestedObject();s["role"]="system";s["content"]=system;JsonObject u=a.createNestedObject();u["role"]="user";u["content"]=text;String payload;serializeJson(body,payload);int code=cl.http.POST(payload);if(code!=200){error=requestError(code);return "";}DynamicJsonDocument r(65536);if(!readJSON(cl,r)){error="Ungueltige oder zu grosse KI-Antwort.";return "";}String result=r["choices"][0]["message"]["content"]|"";if(!result.length())error="Das Modell hat keinen Antworttext geliefert.";return result;}
static String transcribe(const Config&c,const uint8_t*wav,size_t n,String&err){String key=speechKey(c);if(c.speech=="None"||!key.length()||!c.stt.length()){err="Speech-Anbieter, Modell und Key konfigurieren.";return "";}Cloud cl;if(!cl.begin(base(c.speech)+"/audio/transcriptions")){err="STT: TLS nicht verfuegbar.";return "";}String boundary="Aura"+randomHex(12);String start="--"+boundary+"\r\nContent-Disposition: form-data; name=\"language\"\r\n\r\nde\r\n--"+boundary+"\r\nContent-Disposition: form-data; name=\"model\"\r\n\r\n"+c.stt+"\r\n--"+boundary+"\r\nContent-Disposition: form-data; name=\"file\"; filename=\"voice.wav\"\r\nContent-Type: audio/wav\r\n\r\n";String end="\r\n--"+boundary+"--\r\n";size_t total=start.length()+n+end.length();uint8_t*p=(uint8_t*)heap_caps_malloc(total,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);if(!p){err="Nicht genug PSRAM.";return "";}memcpy(p,start.c_str(),start.length());memcpy(p+start.length(),wav,n);memcpy(p+start.length()+n,end.c_str(),end.length());cl.http.addHeader("Authorization","Bearer "+key);cl.http.addHeader("Content-Type","multipart/form-data; boundary="+boundary);int code=cl.http.POST(p,total);free(p);if(code!=200){err=requestError(code);return "";}DynamicJsonDocument r(8192);if(!readJSON(cl,r)){err="STT-Antwort ungueltig.";return "";}return r["text"]|"";}
static void speak(const Config&c,String text){if(cancelJob||c.speech=="None"||!c.tts.length()||!speechKey(c).length())return;if(text.length()>900)text=text.substring(0,900);status("Sprachausgabe wird erstellt");Cloud cl;if(!cl.begin(base(c.speech)+"/audio/speech")){status("TTS: TLS-Fehler");return;}cl.http.addHeader("Authorization","Bearer "+speechKey(c));cl.http.addHeader("Content-Type","application/json");DynamicJsonDocument j(4096);j["model"]=c.tts;j["input"]=text;j["voice"]=c.voice;bool pcm=c.speech=="OpenRouter"&&c.tts.startsWith("google/");j["response_format"]=pcm?"pcm":"wav";String p;serializeJson(j,p);int code=cl.http.POST(p);if(code!=200){status("TTS Fehler "+String(code));return;}Buffer b(2*1024*1024);if(!b.data||cl.http.writeToStream(&b)<0||b.overflow){status("TTS: Audio zu gross/Fehler");return;}cl.http.end();status("Spricht");if(!(pcm?Sound::playPCM(b.data,b.len,24000):Sound::playBytes(b.data,b.len))&&!cancelJob)status("TTS: Audio nicht abspielbar");}
static String weather(String city){city.trim();if(!city.length())return "Keine Stadt angegeben.";status("Wetter wird geladen");double lat,lon;String name;{Cloud c;if(!c.begin("https://geocoding-api.open-meteo.com/v1/search?name="+urlencode(city)+"&count=1&language=de&format=json"))return "Wetter: keine Verbindung.";if(c.http.GET()!=200)return "Wetter: Ortssuche fehlgeschlagen.";DynamicJsonDocument j(8192);if(!readJSON(c,j)||j["results"][0].isNull())return "Ort nicht gefunden: "+city;lat=j["results"][0]["latitude"].as<double>();lon=j["results"][0]["longitude"].as<double>();name=j["results"][0]["name"]|"";}
 Cloud c;if(!c.begin("https://api.open-meteo.com/v1/forecast?latitude="+String(lat,4)+"&longitude="+String(lon,4)+"&current=temperature_2m,apparent_temperature,weather_code,wind_speed_10m&timezone=auto"))return "Wetter: keine Verbindung.";if(c.http.GET()!=200)return "Wetterdienst antwortet nicht.";DynamicJsonDocument j(8192);if(!readJSON(c,j)||j["current"]["temperature_2m"].isNull())return "Wetterdaten ungueltig.";JsonObject a=j["current"];int code=a["weather_code"]|0;String desc=code==0?"Klar":code<=3?"Bewoelkt":code<=48?"Nebel":code<=57?"Nieselregen":code<=67?"Regen":code<=77?"Schnee":code<=82?"Schauer":code<=86?"Schneeschauer":"Gewitter";String s=name+": "+String(a["temperature_2m"].as<float>(),1)+" C, "+desc+"\nGefuehlt "+String(a["apparent_temperature"].as<float>(),1)+" C, Wind "+String(a["wind_speed_10m"].as<float>(),0)+" km/h";mutate(&State::weather,s);return s;}
