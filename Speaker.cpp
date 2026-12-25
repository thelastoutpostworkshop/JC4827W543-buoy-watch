#include "Speaker.h"
#include <Arduino.h>
#include <atomic>
#include <driver/i2s_std.h>
#include "Chime.h"

namespace speaker {
namespace {
// JC4827W543C, onboard NS4168 driving the two-pin P7 speaker output.
constexpr gpio_num_t bclk=GPIO_NUM_42, ws=GPIO_NUM_2, dout=GPIO_NUM_41;
constexpr unsigned frames=chime::sampleRate/200;  // 5 ms per DMA descriptor
constexpr unsigned descriptors=4;
constexpr size_t count=sizeof(chime::samples)/sizeof(chime::samples[0]);
// Q15 amplitude, approximately 3.5 dB per step.
constexpr int gain[]={0,872,1305,1952,2920,4369,6538,9783,14637,21898,32768};
i2s_chan_handle_t tx=nullptr;
TaskHandle_t worker=nullptr;
// The sequence number distinguishes repeated plays at the same volume.
constexpr unsigned volumeMask=15;
constexpr unsigned cueBits=31u<<4;
constexpr unsigned generation=1u<<9;
std::atomic<unsigned> request{0};

// Short, nonmusical effects generated at the output sample rate. No extra
// audio assets. Each pattern ends with a pause to separate simultaneous alerts.
struct Effect {
  struct Pattern { int pulses,onMs,gapMs,fromHz,toHz,noise; };
  static constexpr Pattern patterns[]={
    {2,290,100,540,240,94},    // waves: two washes
    {1,620,140,510,1780,65},   // wind: gust with a rising whistle
    {1,350,180,920,185,8},     // pressure: falling buzz
    {3,95,85,610,1400,4},      // water: three bubbles
    {4,155,60,1630,720,18}     // hurricane: four rapid sweeps
  };
  static constexpr unsigned perMs=chime::sampleRate/1000;
  unsigned mask,phase=0,noise=0x97531U;
  int filtered=0;

  size_t length() const {
    size_t total=0;
    for (int i=0;i<5;++i) if (mask&(1u<<i)) {
      const auto &p=patterns[i];
      total+=p.pulses*(p.onMs+p.gapMs)*perMs;
    }
    return total;
  }

  int sample(size_t pos) {
    for (int i=0;i<5;++i) if (mask&(1u<<i)) {
      const auto &p=patterns[i];
      const unsigned period=(p.onMs+p.gapMs)*perMs;
      if (pos>=p.pulses*period) {pos-=p.pulses*period;continue;}
      const int t=pos%period,n=p.onMs*perMs;
      if (t>=n) return 0;
      // Triangle chirp mixed with filtered noise. Shape each edge to avoid clicks.
      int hz=p.fromHz+(p.toHz-p.fromHz)*t/n;
      phase=(phase+hz)%chime::sampleRate;
      int tone=abs(int(phase)-chime::sampleRate/2)*50000/(chime::sampleRate/2)-25000;
      noise=noise*1664525u+1013904223u;
      filtered+=(int(noise>>16)-32768-filtered)/3;
      int mix=(tone*(100-p.noise)+filtered*p.noise)/100;
      int attack=(i<2)?n/3:n/10;
      int release=(i==4)?n/5:n/2;
      if (t<attack) return mix*t/attack;
      if (t>=n-release) return mix*(n-1-t)/release;
      return mix;
    }
    return 0;
  }
};

void silencePins() {
  for (int pin : {int(bclk),int(ws),int(dout)}) {
    pinMode(pin,OUTPUT);
    digitalWrite(pin,LOW);
  }
}

void playback(void *) {
  int16_t stereo[frames*2];
  for (;;) {
    ulTaskNotifyTake(pdTRUE,portMAX_DELAY);
    unsigned ticket=request.load();
    const unsigned volume=ticket&volumeMask;
    if (!volume) continue;
    Effect effect{(ticket&cueBits)>>4};
    size_t length=effect.mask?effect.length():count;
    size_t pos=0;
    bool interrupted=false;
    esp_err_t status=ESP_OK;
    while (pos<length && !interrupted) {
      interrupted=((request.load()^ticket)&~cueBits)!=0;
      for (unsigned i=0;i<frames;++i) {
        int sample=0;
        if (pos<length) {
          // Ramp the first and final blocks, including a skip or replay.
          unsigned ramp=frames;
          if (pos<frames) ramp=pos;
          if (length-pos-1<ramp) ramp=length-pos-1;
          if (interrupted && frames-1-i<ramp) ramp=frames-1-i;
          int scale=gain[volume]*int(ramp)/int(frames);
          int source=effect.mask?effect.sample(pos):chime::samples[pos];
          sample=source*scale/32768;
          ++pos;
        }
        stereo[2*i]=stereo[2*i+1]=int16_t(sample);
      }
      size_t written=0;
      status=i2s_channel_write(tx,stereo,sizeof(stereo),&written,100);
      if (status==ESP_OK && written!=sizeof(stereo)) status=ESP_FAIL;
      if (status!=ESP_OK) break;
    }
    // Drain the last samples before advertising completion. DMA clears each
    // transmitted block, so the always-enabled amp receives zeros at idle.
    if (status==ESP_OK && !interrupted) vTaskDelay(pdMS_TO_TICKS(descriptors*5));
    // A separate NHC publication may add another cue during this one.
    unsigned state=request.load();
    while (!((state^ticket)&~cueBits)) {
      unsigned rest=state&~(ticket&cueBits);
      if (request.compare_exchange_weak(state,(rest&cueBits)?rest:0)) break;
    }
    if (status!=ESP_OK)
      Serial.printf("[Speaker] Write error %s after %u samples\n",esp_err_to_name(status),unsigned(pos));
    else
      Serial.printf("[Speaker] %s %u samples at volume %u cues=%u\n",interrupted?"Stopped":"Completed",unsigned(pos),volume,effect.mask);
  }
}
} // namespace

void begin() {
  if (worker) return;
  silencePins();
  i2s_chan_config_t channel=I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_AUTO,I2S_ROLE_MASTER);
  channel.dma_desc_num=descriptors;
  channel.dma_frame_num=frames;
  channel.auto_clear_after_cb=true;
  i2s_std_config_t cfg={
    .clk_cfg=I2S_STD_CLK_DEFAULT_CONFIG(chime::sampleRate),
    .slot_cfg=I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT,I2S_SLOT_MODE_STEREO),
    .gpio_cfg={.mclk=I2S_GPIO_UNUSED,.bclk=bclk,.ws=ws,.dout=dout,.din=I2S_GPIO_UNUSED}
  };
  esp_err_t err=i2s_new_channel(&channel,&tx,nullptr);
  if (err==ESP_OK) err=i2s_channel_init_std_mode(tx,&cfg);
  if (err==ESP_OK) err=i2s_channel_enable(tx);
  if (err==ESP_OK) {
    if (xTaskCreate(playback,"Chime",5120,nullptr,2,&worker)==pdPASS) {
      Serial.printf("[Speaker] Ready I2S 42/2/41 %d Hz, %u samples\n",chime::sampleRate,unsigned(count));
      return;
    }
    err=ESP_ERR_NO_MEM;
    i2s_channel_disable(tx);
  }
  if (tx) i2s_del_channel(tx);
  tx=nullptr;
  worker=nullptr;
  silencePins();
  Serial.printf("[Speaker] Setup error %s\n",esp_err_to_name(err));
}

bool available() {return worker!=nullptr;}
bool playing() {return (request.load()&volumeMask)!=0;}

void play(unsigned volume) {
  if (!worker) return;
  if (volume>10) volume=10;
  request.store(((request.load()&~(generation-1))+generation)|volume);
  if (volume) xTaskNotifyGive(worker);
}
void alert(unsigned mask,unsigned volume) {
  mask=(mask<<4)&cueBits;
  if (!worker || !volume || !mask) return;
  if (volume>10) volume=10;
  unsigned state=request.load();
  for (;;) {
    // Leave a manually selected preview or startup sound alone.
    if ((state&volumeMask) && !(state&cueBits)) return;
    unsigned next=(state&cueBits)?state|mask:((state&~(generation-1))+generation)|volume|mask;
    if (request.compare_exchange_weak(state,next)) break;
  }
  xTaskNotifyGive(worker);
}
void stop() {play(0);}
} // namespace speaker
