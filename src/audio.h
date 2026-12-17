#pragma once
#include <Arduino.h>
#include <Wire.h>
#include <FS.h>
#include <driver/i2s.h>
#include <esp_heap_caps.h>
#include <atomic>
extern SemaphoreHandle_t wireLock;
extern std::atomic<bool> cancelJob;
extern std::atomic<int> volume;
extern std::atomic<int> meter;
namespace Sound {
static bool ready=false;
static constexpr int RATE=16000;
static bool reg(uint8_t r,uint8_t v){xSemaphoreTake(wireLock,portMAX_DELAY);Wire.beginTransmission(0x18);Wire.write(r);Wire.write(v);bool ok=Wire.endTransmission()==0;xSemaphoreGive(wireLock);return ok;}
static bool init(){
 pinMode(1,OUTPUT);digitalWrite(1,HIGH);
 i2s_config_t c={}; c.mode=(i2s_mode_t)(I2S_MODE_MASTER|I2S_MODE_TX|I2S_MODE_RX);c.sample_rate=RATE;c.bits_per_sample=I2S_BITS_PER_SAMPLE_16BIT;c.channel_format=I2S_CHANNEL_FMT_RIGHT_LEFT;c.communication_format=I2S_COMM_FORMAT_STAND_I2S;c.intr_alloc_flags=ESP_INTR_FLAG_LEVEL1;c.dma_buf_count=6;c.dma_buf_len=256;c.tx_desc_auto_clear=true;c.fixed_mclk=RATE*256;
 i2s_pin_config_t p={};p.mck_io_num=4;p.bck_io_num=5;p.ws_io_num=7;p.data_out_num=8;p.data_in_num=6;
 if(i2s_driver_install(I2S_NUM_0,&c,0,nullptr)!=ESP_OK)return false;if(i2s_set_pin(I2S_NUM_0,&p)!=ESP_OK)return false;
 if(!reg(0,0x1f))return false;delay(20);reg(0,0); // 256 Fs, 16-bit I2S, analog mic
 const uint8_t r[][2]={{1,0x3f},{2,8},{3,0x10},{4,0x10},{5,0},{6,3},{7,0},{8,0xff},{9,0x0c},{10,0x0c},{11,0},{12,0},{13,1},{14,2},{0x12,0},{0x13,0x10},{0x14,0x1a},{0x15,0},{0x16,0x24},{0x17,0xc8},{0x1b,0x0a},{0x1c,0x6a},{0x31,0},{0x32,0xbf},{0x37,8},{0,0x80}};
 for(auto &x:r)if(!reg(x[0],x[1]))return false;delay(30);ready=true;return true;
}
static void amp(bool enabled){digitalWrite(1,enabled?LOW:HIGH);if(!enabled)i2s_zero_dma_buffer(I2S_NUM_0);}
static void put16(uint8_t*p,uint16_t v){p[0]=v;p[1]=v>>8;}
static void put32(uint8_t*p,uint32_t v){for(int i=0;i<4;i++)p[i]=v>>(8*i);}
static uint16_t get16(const uint8_t*p){return p[0]|(p[1]<<8);}
static uint32_t get32(const uint8_t*p){return uint32_t(p[0])|(uint32_t(p[1])<<8)|(uint32_t(p[2])<<16)|(uint32_t(p[3])<<24);}
static void header(uint8_t*p,size_t n){memcpy(p,"RIFF",4);put32(p+4,n+36);memcpy(p+8,"WAVEfmt ",8);put32(p+16,16);put16(p+20,1);put16(p+22,1);put32(p+24,RATE);put32(p+28,RATE*2);put16(p+32,2);put16(p+34,16);memcpy(p+36,"data",4);put32(p+40,n);}
static uint8_t* record(size_t &n,int seconds=5){n=0;if(!ready)return nullptr;amp(false);reg(0x31,0x60);size_t maxBytes=RATE*2*seconds;uint8_t *wav=(uint8_t*)heap_caps_malloc(maxBytes+44,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);if(!wav){reg(0x31,0);return nullptr;}
 int16_t block[512];size_t done=0;uint32_t start=millis(); // discard buffered samples before recording
 for(int i=0;i<8;i++){size_t z;i2s_read(I2S_NUM_0,block,sizeof(block),&z,pdMS_TO_TICKS(40));}
 while(done<maxBytes&&!cancelJob&&millis()-start<(uint32_t)(seconds*1000+1200)){size_t got=0;if(i2s_read(I2S_NUM_0,block,sizeof(block),&got,pdMS_TO_TICKS(100))!=ESP_OK)continue;int peak=0;for(size_t i=0;i+1<got/2&&done<maxBytes;i+=2){int16_t v=block[i];put16(wav+44+done,(uint16_t)v);done+=2;peak=max(peak,abs((int)v));}meter=peak;}
 meter=0;reg(0x31,0);if(cancelJob||done<3200){free(wav);return nullptr;}header(wav,done);n=done+44;return wav;}
// PCM WAV, 16-bit mono/stereo. Resample to the codec's known 16 kHz clock.
static bool play(Stream&f,size_t total){if(!ready||total<44)return false;uint8_t h[12];if(f.readBytes(h,12)!=12||memcmp(h,"RIFF",4)||memcmp(h+8,"WAVE",4))return false;size_t pos=12;int rate=0,ch=0,bits=0,format=0;uint32_t bytes=0;
 while(pos+8<=total){uint8_t c[8];if(f.readBytes(c,8)!=8)return false;pos+=8;uint32_t len=get32(c+4);if(!memcmp(c,"data",4)){bytes=min((size_t)len,total-pos);if(len==0xffffffff)bytes=total-pos;break;}if(len>total-pos||len>1024*1024)return false;uint32_t skip=len;if(!memcmp(c,"fmt ",4)){uint8_t fmt[16];if(len<16||f.readBytes(fmt,16)!=16)return false;format=get16(fmt);ch=get16(fmt+2);rate=get32(fmt+4);bits=get16(fmt+14);skip-=16;}for(uint32_t i=0;i<skip+(len&1);i++)if(f.read()<0)return false;pos+=len+(len&1);}
 if(format!=1||bits!=16||(ch!=1&&ch!=2)||rate<8000||rate>96000||!bytes)return false;
 uint8_t in[1024];int16_t out[512];size_t nout=0;uint32_t phase=0;amp(true);bool ok=true;
 while(bytes>=size_t(ch*2)&&!cancelJob){size_t want=min((size_t)bytes,sizeof(in));want-=want%(ch*2);size_t got=f.readBytes(in,want);if(got!=want){ok=false;break;}bytes-=got;int peak=0;for(size_t i=0;i+ch*2<=got;i+=ch*2){int v=(int16_t)get16(in+i);if(ch==2)v=(v+(int16_t)get16(in+i+2))/2;v=v*volume.load()/100;peak=max(peak,abs(v));phase+=RATE;while(phase>=(uint32_t)rate){phase-=rate;out[nout++]=v;out[nout++]=v;if(nout==512){size_t w=0;if(i2s_write(I2S_NUM_0,out,sizeof(out),&w,pdMS_TO_TICKS(500))!=ESP_OK||w!=sizeof(out)){ok=false;break;}nout=0;}}if(!ok)break;}meter=peak;if(!ok)break;}
 if(ok&&!cancelJob&&nout){size_t w;i2s_write(I2S_NUM_0,out,nout*2,&w,pdMS_TO_TICKS(500));}if(ok&&!cancelJob)delay(110);amp(false);meter=0;return ok&&!cancelJob;}
class MemoryStream:public Stream{const uint8_t*p;size_t n,i=0;public:MemoryStream(const uint8_t*p,size_t n):p(p),n(n){}int available()override{return n-i;}int read()override{return i<n?p[i++]:-1;}int peek()override{return i<n?p[i]:-1;}void flush()override{}size_t write(uint8_t)override{return 0;}};
static bool playBytes(const uint8_t*p,size_t n){MemoryStream s(p,n);return play(s,n);}
static bool playPCM(const uint8_t*p,size_t n,int rate){if(n<2||n>2*1024*1024)return false;n&=~size_t(1);uint8_t* wav=(uint8_t*)heap_caps_malloc(n+44,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);if(!wav)return false;header(wav,n);put32(wav+24,rate);put32(wav+28,rate*2);memcpy(wav+44,p,n);bool ok=playBytes(wav,n+44);free(wav);return ok;}
}
namespace Sound {
static void beep(){if(!ready)return;int16_t b[256];amp(true);for(int k=0;k<12;k++){for(int i=0;i<128;i++){int16_t v= ((k*128+i)%20<10?1000:-1000)*volume.load()/100;b[2*i]=b[2*i+1]=v;}size_t w;i2s_write(I2S_NUM_0,b,sizeof(b),&w,pdMS_TO_TICKS(100));}delay(60);amp(false);}
// On-device energy detection, NOT on-device keyword recognition. Audio only uploaded on speech.
static uint8_t* listen(size_t &n,int threshold,const std::atomic<bool>&occupied,const std::atomic<bool>&enabled,const std::atomic<bool>&active){
 n=0;if(!ready||!enabled)return nullptr;amp(false);reg(0x31,0x60);
 const size_t maxSamples=RATE*6, pre=RATE/4;uint8_t* wav=(uint8_t*)heap_caps_malloc(maxSamples*2+44,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);if(!wav){reg(0x31,0);return nullptr;}
 int16_t block[512];size_t at=0,seen=0,done=0;bool triggered=false;int consecutive=0,silent=0;uint32_t start=millis();
 while(enabled&&!occupied&&active&&millis()-start<(triggered?7500u:1200u)){
 size_t got=0;if(i2s_read(I2S_NUM_0,block,sizeof(block),&got,pdMS_TO_TICKS(90))!=ESP_OK||got<4)continue;int64_t sum=0;size_t samples=got/4;for(size_t i=0;i<samples;i++){int v=block[2*i];sum+=int64_t(v)*v;}int rms=sqrt(double(sum)/samples);meter=rms*3;bool loud=rms>=threshold;
 if(!triggered){for(size_t i=0;i<samples;i++){put16(wav+44+2*at,(uint16_t)block[2*i]);at=(at+1)%pre;seen=min(pre,seen+1);}consecutive=loud?consecutive+1:0;if(consecutive>=3){ // rotate ring in-place using a small scratch buffer
  uint8_t* tmp=(uint8_t*)malloc(seen*2);if(!tmp)break;size_t first=(at+pre-seen)%pre;for(size_t i=0;i<seen;i++){size_t src=(first+i)%pre;tmp[2*i]=wav[44+2*src];tmp[2*i+1]=wav[45+2*src];}memcpy(wav+44,tmp,seen*2);free(tmp);done=seen;triggered=true;silent=0;}
 }else{for(size_t i=0;i<samples&&done<maxBytesSamples;i++)put16(wav+44+2*done++,(uint16_t)block[2*i]);silent=loud?0:silent+samples;if(silent>=RATE||done>=maxSamples)break;}
 }
 meter=0;reg(0x31,0);if(!triggered||done<RATE/3||occupied||!enabled){free(wav);return nullptr;}header(wav,done*2);n=done*2+44;return wav;
}
}
