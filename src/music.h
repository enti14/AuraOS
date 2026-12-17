#pragma once
#include <SD_MMC.h>
#include <AudioFileSource.h>
#include <AudioGeneratorMP3.h>
#include <AudioOutput.h>
// Reuse the single duplex I2S driver; never install a second driver.
namespace Music {
static bool sdMounted=false;
static bool mountSD(){if(sdMounted && SD_MMC.cardType()!=CARD_NONE)return true;SD_MMC.end();SD_MMC.setPins(38,40,39);sdMounted=SD_MMC.begin("/sdcard",true,false);return sdMounted;}
static bool isMP3(String s){s.toLowerCase();return s.endsWith(".mp3");}
class Source:public AudioFileSource {
 Stream& in; uint32_t size,pos=0; bool opened=true;
 public: Source(Stream&s,uint32_t n=0):in(s),size(n){}
 uint32_t read(void* p,uint32_t n) override {if(!opened||cancelJob)return 0;if(size)n=min(n,size-pos);if(!n)return 0;uint32_t got=in.readBytes((char*)p,n);pos+=got;return got;}
 bool isOpen() override{return opened;} bool close() override{opened=false;return true;} uint32_t getSize() override{return size;} uint32_t getPos() override{return pos;}
};
class Sink:public AudioOutput {
 int rate=44100,ch=2;uint32_t phase=0;int16_t block[512];size_t used=0;bool failed=false;bool playing=false;uint32_t samples=0;int peak=0;
 bool send(){if(!used)return true;size_t bytes=used*2,w=0;bool ok=i2s_write(I2S_NUM_0,block,bytes,&w,pdMS_TO_TICKS(350))==ESP_OK&&w==bytes;used=0;meter=peak;peak=0;failed|=!ok;return ok;}
 public: bool SetRate(int r)override{rate=max(8000,r);phase=0;return true;}bool SetChannels(int c)override{ch=c;return true;}
 bool begin()override{if(!Sound::ready)return false;Sound::amp(true);playing=true;return true;}
 bool ConsumeSample(int16_t s[2])override{if(cancelJob||failed)return false;int v=(ch==1?s[0]:(int(s[0])+s[1])/2)*volume.load()/100;peak=max(peak,abs(v));phase+=Sound::RATE;while(phase>=uint32_t(rate)){phase-=rate;block[used++]=v;block[used++]=v;if(used==512&&!send())return false;}samples++;return true;}
 bool stop()override{if(playing){if(!cancelJob&&!failed){send();delay(100);}Sound::amp(false);playing=false;}meter=0;return !failed;}
 bool broken(){return failed;}
 bool good(){return !failed&&samples>100&&!cancelJob;}
};
static bool mp3(Stream&s,uint32_t size=0){Source src(s,size);Sink sink;AudioGeneratorMP3 decoder;if(!decoder.begin(&src,&sink)){sink.stop();return false;}while(!cancelJob&&decoder.isRunning()){if(!decoder.loop())break; if(sink.broken())break;vTaskDelay(1);}if(decoder.isRunning())decoder.stop();sink.stop();return sink.good();}
static bool rawPCM(Stream&s, bool(*tick)()=nullptr){if(!Sound::ready)return false;Sound::amp(true);uint8_t in[512];int16_t out[512];bool ok=true;while(!cancelJob){size_t n=s.readBytes(in,sizeof(in));if(n==0){ok=false;break;}n&=~size_t(1);int peak=0;for(size_t i=0;i<n/2;i++){int v=int16_t(Sound::get16(in+2*i))*volume.load()/100;out[2*i]=out[2*i+1]=v;peak=max(peak,abs(v));}size_t w=0;if(i2s_write(I2S_NUM_0,out,n*2,&w,pdMS_TO_TICKS(350))!=ESP_OK||w!=n*2){ok=false;break;}meter=peak;if(tick&&!tick())break;}Sound::amp(false);meter=0;return ok;}
}
