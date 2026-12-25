// Portable boot sequence, asset and touch checks. With an output filename,
// also write 30 fps RGB565 frames for the video preview.
#include "../Touch.h"
#include "../Chime.h"
#include "../MakerQR.h"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <vector>

int main(int argc,char **argv) {
  constexpr int pixels=screen::height*screen::width;
  constexpr int frames=30*screen::introDuration/1000;
  static_assert(chime::sampleRate==48000,"Use a supported NS4168 sample rate");
  static_assert(sizeof(chime::samples)/sizeof(chime::samples[0])==
                chime::sampleRate*screen::introDuration/1000,"Intro and audio lengths differ");
  int peak=0;
  for(int16_t sample:chime::samples) if(abs(int(sample))>peak) peak=abs(int(sample));
  assert(peak>1000 && peak<32767);
  assert(abs(chime::samples[0])<5 && abs(chime::samples[chime::sampleRate*38/10-1])<5);

  screen::View v{};
  std::vector<uint16_t> buffer(pixels+2,0xC35C);
  uint16_t *frame=buffer.data()+1;
  screen::begin(frame);
  FILE *stream=argc>1?fopen(argv[1],"wb"):nullptr;
  assert(argc==1 || stream);
  v.startIntro(2300);
  std::vector<uint16_t> last;
  for(int i=0;i<frames;++i) {
    v.animMs=v.introStart+1000*i/30;
    assert(!v.finishIntro(v.animMs));
    screen::draw(v);
    assert(buffer.front()==0xC35C && buffer.back()==0xC35C);
    if(i<frames-4) assert(buffer!=last);
    last=buffer;
    if(stream && fwrite(frame,2,pixels,stream)!=pixels) return 1;
  }
  if(stream) fclose(stream);
  assert(v.finishIntro(v.introStart+screen::introDuration) && v.page==screen::Page::Home);

  // The QR area includes sixteen white pixels on every edge in every theme.
  v.page=screen::Page::About;
  for(int theme=0;theme<4;++theme) {
    v.options.theme=theme;
    screen::draw(v);
    for(int y=0;y<180;++y) for(int x=0;x<180;++x) {
      auto c=frame[(53+y)*screen::width+286+x];
      assert(c==(makerQR::dark(x/4-4,y/4-4)?0:0xffff));
    }
  }
  v.page=screen::Page::Settings;
  v.settingsTab=screen::SettingsTab::Sound;
  Touch touch;
  auto tap=[&](int x,int y) {
    uint8_t report[]={0x81,0,uint8_t(x),uint8_t(x>>8),uint8_t(y),uint8_t(y>>8)};
    Touch::Result press=touch.update(report,1200,v,false);
    report[0]=0x80;
    assert(touch.update(report,1240,v,false)==Touch::None);
    return press;
  };
  for(int x=230;x<392;++x) {
    tap(x,62);
    assert(v.options.valid() && v.options.volume>=1 && v.options.volume<=10);
  }
  v.speakerReady=false;
  assert(tap(120,150)==Touch::Repaint);
  assert(tap(353,150)==Touch::Replay && v.page==screen::Page::Intro);
  assert(tap(380,244)==Touch::Silence && v.page==screen::Page::Settings);
  v.startIntro(0);
  // On a fresh board, a skip may overlap the setup portal's Cancel button.
  uint8_t skip[]={0x81,0,174,1,245,0};
  assert(touch.update(skip,25,v,true)==Touch::Silence);
  assert(touch.update(skip,39,v,true)==Touch::None);
  skip[0]=0x80;
  assert(touch.update(skip,61,v,true)==Touch::None);
  assert(v.page==screen::Page::Settings);
  printf("%d frames, four QR themes, chime, skip and volume checks passed\n",frames);
}
