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
std::atomic<unsigned> request{0};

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
    size_t pos=0;
    bool interrupted=false;
    esp_err_t status=ESP_OK;
    while (pos<count && !interrupted) {
      interrupted=request.load()!=ticket;
      for (unsigned i=0;i<frames;++i) {
        int sample=0;
        if (pos<count) {
          // Ramp the first and final blocks, including a skip or replay.
          unsigned ramp=frames;
          if (pos<frames) ramp=pos;
          if (count-pos-1<ramp) ramp=count-pos-1;
          if (interrupted && frames-1-i<ramp) ramp=frames-1-i;
          int scale=gain[volume]*int(ramp)/int(frames);
          sample=int(chime::samples[pos++])*scale/32768;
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
    request.compare_exchange_strong(ticket,0);
    if (status!=ESP_OK)
      Serial.printf("[Speaker] Write error %s after %u samples\n",esp_err_to_name(status),unsigned(pos));
    else
      Serial.printf("[Speaker] %s %u samples at volume %u\n",interrupted?"Stopped":"Completed",unsigned(pos),volume);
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
  request.store(((request.load()&~volumeMask)+16u)|volume);
  if (volume) xTaskNotifyGive(worker);
}
void stop() {play(0);}
} // namespace speaker
