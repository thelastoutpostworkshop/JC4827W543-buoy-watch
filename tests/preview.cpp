// Render the firmware's exact RGB565 framebuffer using saved NOAA inputs.
#include "../Screen.h"
#include "../TouchCheck.h"
#include "../AlertAudio.h"
#include <cstdio>
#include <cstdlib>
#include <cassert>
#include <vector>

static uint16_t pixels[screen::height*screen::width];
static void checkOptions() {
  // An actual v1 layout: seven bytes of flags, then ten 12-byte station IDs.
  uint8_t old[127]={1,1,4,2,3,2,0};
  memcpy(old+7,"44097",6);
  memcpy(old+19,"51001",6);
  Options o;
  assert(o.restore(old,sizeof(old)) && o.valid());
  assert(o.units && o.brightness==4 && o.refreshMinutes()==15 && o.rotateSeconds()==60);
  assert(!o.automatic && o.slot("44097")==0 && o.slot("51001")==1);
  assert(!o.windMode && !o.reducedMotion && o.startMetric==buoy::Waves);
  auto value=[&](int metric,float input,float expected,const char *unit) {
    assert(fabsf(o.displayValue(input,metric)-expected)<.001f);
    assert(!strcmp(o.unit(metric),unit));
  };
  value(buoy::Waves,1,3.28084f,"ft");
  value(buoy::Wind,10,22.36936f,"mph");
  value(buoy::Pressure,1013.25f,29.92126f,"inHg");
  value(buoy::Cold,-2,28.4f,"F");
  value(buoy::Warm,20,68.f,"F");
  value(buoy::Rising,1,3.28084f,"ft/h");
  o.units=0;
  value(buoy::Wind,10,10,"m/s");
  value(buoy::Pressure,1013.25f,1013.25f,"hPa");
  value(buoy::Cold,-2,-2,"C");
  value(buoy::Waves,1,1,"m");
  o.windMode=1;
  value(buoy::Wind,10,36,"km/h");
  o.windMode=2;
  value(buoy::Wind,10,19.43844f,"kn");
  o.units=1;
  value(buoy::Wind,10,19.43844f,"kn");
  o.reducedMotion=1;
  o.startMetric=buoy::Cold;
  uint8_t v2[130];
  memcpy(v2,&o,sizeof(v2));
  v2[0]=2;
  Options upgraded;
  assert(upgraded.restore(v2,sizeof(v2)) && !memcmp(&upgraded,&o,sizeof(o)));
  assert(upgraded.useUTC==0 && upgraded.zone==0);
  o.useUTC=1;
  o.zone=zoneCount-1;
  uint8_t v3[132];
  memcpy(v3,&o,sizeof(v3));
  v3[0]=3;
  upgraded.hour12=1;
  assert(upgraded.restore(v3,sizeof(v3)) && !memcmp(&upgraded,&o,sizeof(o)));
  assert(upgraded.hour12==0);
  o.hour12=1;
  uint8_t bytes[sizeof(Options)];
  memcpy(bytes,&o,sizeof(o));
  Options copy;
  assert(copy.restore(bytes,sizeof(bytes)) && !memcmp(&copy,&o,sizeof(o)));
  for (size_t i=0;i<sizeof(bytes);++i) assert(!copy.restore(bytes,i));
  bytes[offsetof(Options,hour12)]=2;
  assert(!copy.restore(bytes,sizeof(bytes)));
  bytes[offsetof(Options,hour12)]=1;
  bytes[offsetof(Options,zone)]=zoneCount;
  assert(!copy.restore(bytes,sizeof(bytes)));
  bytes[offsetof(Options,zone)]=0;
  bytes[offsetof(Options,useUTC)]=2;
  assert(!copy.restore(bytes,sizeof(bytes)));
  bytes[offsetof(Options,useUTC)]=0;
  bytes[offsetof(Options,windMode)]=3;
  assert(!copy.restore(bytes,sizeof(bytes)));
  old[5]=11;
  assert(!copy.restore(old,sizeof(old)) && !memcmp(&copy,&o,sizeof(o)));
  puts("Units, v1/v2/v3 migration, saved time settings and invalid records passed");
}
static void checkClock() {
  Options o;
  auto check=[&](const char *date,const char *expected) {
    char result[24];
    screen::clockLabel(result,buoy::detail::utc(date),o);
    assert(!strcmp(result,expected));
  };
  check("2026 03 08 06 59 ","01:59 EST");
  check("2026 03 08 07 00 ","03:00 EDT");
  check("2026 11 01 05 59 ","01:59 EDT");
  check("2026 11 01 06 00 ","01:00 EST");
  check("2027 01 01 03 30 ","22:30 EST");
  check("2028 02 29 05 00 ","00:00 EST");
  check("","--");
  o.hour12=1;
  check("","--");
  check("2027 01 01 04 59 ","11:59 PM EST");
  check("2027 01 01 05 00 ","12:00 AM EST");
  check("2027 01 01 16 59 ","11:59 AM EST");
  check("2027 01 01 17 00 ","12:00 PM EST");
  check("2027 01 01 18 05 ","1:05 PM EST");
  check("2026 03 08 07 00 ","3:00 AM EDT");
  check("2026 11 01 05 15 ","1:15 AM EDT");
  check("2026 11 01 06 15 ","1:15 AM EST");
  o.hour12=0;
  o.zone=8; // Newfoundland
  check("2026 12 25 12 30 ","09:00 NST");
  check("2026 03 08 05 30 ","03:00 NDT");
  o.zone=6; // Arizona
  check("2026 07 01 16 30 ","09:30 MST");
  o.useUTC=1;
  check("2026 11 01 06 00 ","06:00 UTC");
  o.hour12=1;
  check("2026 11 01 00 00 ","12:00 AM UTC");
  check("2026 11 01 12 00 ","12:00 PM UTC");
  check("2026 11 01 23 59 ","11:59 PM UTC");
  // Audible quiet hours always follow the chosen local zone, even while
  // the display shows UTC or uses a twelve-hour clock.
  auto local=[&](const char *date,int hour,bool quiet) {
    int result=screen::localHour(buoy::detail::utc(date),o);
    assert(result==hour && AlertAudio::quiet(o,result)==quiet);
  };
  o.zone=0;
  local("",-1,true);
  local("2026 12 25 02 59 ",21,false);
  local("2026 12 25 03 00 ",22,true);
  local("2026 12 25 11 59 ",6,true);
  local("2026 12 25 12 00 ",7,false);
  local("2026 03 08 06 59 ",1,true);
  local("2026 03 08 07 00 ",3,true);
  local("2026 11 01 05 30 ",1,true);
  local("2026 11 01 06 30 ",1,true);
  o.zone=8;
  local("2026 07 01 09 29 ",6,true);
  local("2026 07 01 09 30 ",7,false);
  o.zone=6;
  local("2026 07 01 14 00 ",7,false);
  puts("Local clock, UTC, DST boundaries, midnight and half-hour zones passed");
}
static void save(const char *name) {
  FILE *f = fopen(name, "wb");
  if (!f) exit(2);
  fprintf(f,"P6\n480 272\n255\n");
  for (auto c : pixels) {
    fputc((c>>11)*255/31,f);
    fputc(((c>>5)&63)*255/63,f);
    fputc((c&31)*255/31,f);
  }
  fclose(f);
}
int main(int argc,char **argv) {
  if (argc<4) return 1;
  checkOptions();
  checkClock();
  static buoy::Catalog catalog;
  static buoy::History history;
  static Stations stations;
  static extras::Result extra{};
  using screen::Page;
  screen::View v{};
  v.stations=&stations;
  v.utc=strtoul(argv[3],nullptr,10);
  for(int i=1;i<=2;++i) {
    FILE *f=fopen(argv[i],"r");
    if(!f) return 2;
    char line[1024];
    while(fgets(line,sizeof line,f)) {
      if(i==1) catalog.addLine(line);
      else history.addLine(line,catalog,v.utc);
    }
    fclose(f);
  }
  screen::begin(pixels);
  TouchCheck check{};
  check.run(v,pixels);
  if(check.failures || check.live) return 3;
  history.summarize(v.utc,v.feed.data,&stations);
  // Use the same single capture for the daily report, globe, cinema and
  // dashboard. No invented history is added to the daily report.
  static buoy::Daily daily;
  v.feed.fetched=v.utc;
  daily.observe(stations,v.feed,buoy::Logbook{},v.utc);
  v.daily=&daily;
  v.reindex();
  auto &cams=stations.cameras;
  assert(cams.update("<Placemark><name>41004</name></Placemark></kml>"));
  assert(!cams.update("<Placemark><name>12345</name></Placemark>"));
  assert(!cams.update("<Placemark><name>invalid</name></Placemark></kml>"));
  assert(cams.count==1 && !strcmp(cams.ids[0],"41004"));
  cams.count=0;
  if (argc>=6) {
    FILE *f=fopen(argv[5],"rb");
    if(!f) return 7;
    std::vector<char> kml(512*1024);
    size_t n=fread(kml.data(),1,kml.size()-1,f);
    kml[n]=0;
    fclose(f);
    if(!cams.update(kml.data())) return 8;
    printf("Parsed %d camera stations\n",cams.count);
  }
  v.online=true;
  v.wifi="Connected";
  v.feed.status="Updated";
  check.run(v,pixels);
  printf("Simulated %s input: %u checks, %u failures\n",screen::touchController,check.checks,check.failures);
  if(check.failures) return 4;
  std::vector<uint16_t> old(screen::cardPixels,100);
  for (int dx=-480;dx<=480;dx+=12) {
    for (auto &p:pixels) p=200;
    screen::slide(old.data(),dx);
    for(int y=0;y<272;++y) for(int x=0;x<480;++x) {
      bool prior=y>=screen::cardTop && y<screen::seaTop &&
                  (dx>=0? x<480-dx : x>=-dx);
      assert(pixels[y*480+x]==(prior?100:200));
    }
  }
  auto render=[&](Page page,const char *name){
    v.page=page;
    screen::draw(v);
    screen::animate(v,2.5f);
    save(name);
  };
  for(int i=0;i<buoy::Count;++i) {
    char name[32];
    v.metric=i;
    snprintf(name,sizeof name,"buoy-%d.ppm",i);
    render(Page::Home,name);
  }
  v.metric=0;
  strcpy(v.id,v.feed.data.best[0].id);
  render(Page::Daily,"daily.ppm");
  v.globe.advance(1000);
  v.globe.advance(1100);
  render(Page::Globe,"globe.ppm");
  v.overlays=true;
  v.animMs=2500;
  render(Page::Cinema,"cinema.ppm");
  v.overlays=false;
  render(Page::Cinema,"cinema-clear.ppm");
  v.overlays=true;
  v.animMs=0;
  render(Page::AlertSound,"sounds.ppm");
  // A preview of the connecting state needs neither an address nor a QR.
  v.online=false;
  v.wifi="Connecting...";
  v.dashboardUrl[0]=0; v.qr=nullptr; v.qrSize=0;
  render(Page::Web,"web.ppm");
  v.online=true;
  v.wifi="Connected";
  render(Page::Menu,"explore.ppm");
  v.menuMore=true;
  render(Page::Menu,"tools.ppm");
  v.menuMore=false;
  render(Page::Search,"search.ppm");
  if(v.selected()) {
    v.options.homeLat=43.65f;v.options.homeLon=-79.38f;v.options.homeSet=1;
    v.tools.editHome(v.options);
    render(Page::Location,"location.ppm");
    render(Page::Nearby,"nearby.ppm");
    render(Page::Compass,"compass.ppm");
    if(isfinite(v.selected()->direction) && v.selected()->wind>0) {
      std::vector<uint16_t> original(pixels,pixels+480*272);
      v.animMs+=120;
      screen::draw(v);
      assert(memcmp(original.data(),pixels,sizeof(pixels)));
      v.options.reducedMotion=1;
      screen::draw(v);
      original.assign(pixels,pixels+480*272);
      v.animMs+=120;
      screen::draw(v);
      assert(!memcmp(original.data(),pixels,sizeof(pixels)));
      v.options.reducedMotion=0;
    }
    if(stations.top[0][1]>=0) {
      strcpy(v.tools.second,stations.rows[stations.top[0][1]].id);
      render(Page::Compare,"compare.ppm");
    }
    v.options.toggle(v.id);
    strcpy(v.options.pinned,v.id);
    render(Page::Home,"pin.ppm");
    v.options.pinned[0]=0;
    v.options.rotateSaved=1;
    v.options.theme=2;
    render(Page::Home,"amber.ppm");
    v.options.theme=1;
    render(Page::Home,"midnight.ppm");
    v.options.theme=3;
    render(Page::Home,"contrast.ppm");
    v.options.theme=0;
    v.options.region=1;
    v.reindex();
    render(Page::MoreSettings,"watch.ppm");
    v.options.dimStart=22;v.options.sleep=2;
    v.moreTab=1;
    render(Page::MoreSettings,"night.ppm");
    v.moreTab=2;
    render(Page::MoreSettings,"system.ppm");
    v.options=Options{};
    v.reindex();
    v.mapMetric=1;
    v.id[0]=0;
    render(Page::Map,"waves-layer.ppm");
    strcpy(v.id,v.feed.data.best[0].id);
    v.mapMetric=0;
    v.feed.cached=true;
    render(Page::Home,"cached.ppm");
    v.feed.cached=false;
    buoy::Logbook log;
    v.log=&log;
    v.options.levels[0]=4;v.options.levels[1]=12;
    v.options.levels[2]=12;v.options.levels[3]=30;
    log.observe(stations,v.area,v.options,v.utc);
    render(Page::Alerts,"alerts.ppm");
    render(Page::Events,"events.ppm");
    render(Page::Records,"records.ppm");
    render(Page::Network,"network.ppm");
    render(Page::Device,"device.ppm");
    render(Page::TouchTest,"touch.ppm");
    render(Page::ColorTest,"colors.ppm");
    // Replay a synthetic advisory and trends without saving them in the data feed.
    stations.cyclones.count=1;stations.cyclones.fetched=v.utc;
    stations.cyclones.rows[0]={"AL012026","Example","Hurricane Cat 2",26,-77,46,v.utc};
    strcpy(v.stormId,"AL012026");
    render(Page::Cyclones,"demo-storms.ppm");
    render(Page::StormDetail,"demo-storm.ppm");
    stations.cyclones={};
    auto &r=stations.rows[stations.top[0][0]];
    auto original=r;
    for(int m=0;m<4;++m) {r.deltaMinutes[m]=45;r.delta[m]=m==2?-2:3;}
    v.reindex();
    render(Page::StormWatch,"demo-watch.ppm");
    render(Page::Station,"demo-arrows.ppm");
    r=original;
    v.options=Options{};
    v.log=nullptr;
    v.reindex();
  }
  render(Page::Station,"detail.ppm");
  render(Page::Scene,"scene.ppm");
  render(Page::Menu,"menu.ppm");
  render(Page::Settings,"settings.ppm");
  v.settingsTab=screen::SettingsTab::Sound;
  render(Page::Settings,"sound.ppm");
  render(Page::About,"about.ppm");
  v.introStart=0;
  v.animMs=400;render(Page::Intro,"intro-early.ppm");
  v.animMs=1100;render(Page::Intro,"intro.ppm");
  v.animMs=2350;render(Page::Intro,"intro-late.ppm");
  v.animMs=3550;render(Page::Intro,"intro-transition.ppm");
  v.options.reducedMotion=1;
  screen::draw(v);
  std::vector<uint16_t> frozen(pixels,pixels+480*272);
  v.animMs=3400;screen::draw(v);
  assert(!memcmp(pixels,frozen.data(),sizeof(pixels)));
  v.options.reducedMotion=0;
  v.animMs=0;
  v.settingsTab=screen::SettingsTab::Display;
  render(Page::Settings,"display.ppm");
  v.settingsTab=screen::SettingsTab::Time;
  render(Page::Settings,"time.ppm");
  v.options.hour12=1;
  render(Page::Settings,"time-12.ppm");
  render(Page::Home,"dashboard-12.ppm");
  render(Page::Station,"station-12.ppm");
  v.options.hour12=0;
  v.options.useUTC=1;
  render(Page::Settings,"time-utc.ppm");
  v.options.useUTC=0;
  v.settingsTab=screen::SettingsTab::General;
  v.options.units=1;
  render(Page::Settings,"imperial.ppm");
  render(Page::Station,"detail-us.ppm");
  v.options.windMode=2;
  v.metric=buoy::Wind;
  render(Page::Home,"wind-kn.ppm");
  v.options.reducedMotion=1;
  screen::animate(v,0);
  std::vector<uint16_t> still(pixels,pixels+480*272);
  screen::animate(v,12.5f);
  assert(!memcmp(still.data(),pixels,sizeof(pixels)));
  v.options=Options{};
  v.metric=buoy::Waves;
  render(Page::Top,"ranking.ppm");
  render(Page::Map,"map.ppm");
  if(v.selected()) {
    v.map.lon=v.selected()->lon;
    v.map.lat=v.selected()->lat;
    v.map.changeZoom(4);
    render(Page::Map,"zoom.ppm");
    v.options.toggle(v.id);
    render(Page::Saved,"saved.ppm");
  }
  if (argc>=5) {
    FILE *f=fopen(argv[4],"rb");
    if(!f) return 5;
    std::vector<char> text(1536*1024);
    size_t n=fread(text.data(),1,text.size()-1,f);
    text[n]=0;
    fclose(f);
    if(!extras::parseHistory(text.data(),v.utc,extra.history)) return 6;
    extra.status=extras::Status::Ready;
    strcpy(extra.id,v.id);
    v.extra=&extra;
    render(Page::Trend,"trend.ppm");
    std::vector<uint16_t> plotted(pixels+70*480,pixels+217*480);
    v.options.hour12=1;
    render(Page::Trend,"trend-12.ppm");
    assert(!memcmp(plotted.data(),pixels+70*480,plotted.size()*sizeof(uint16_t)));
    v.options.hour12=0;
    v.options.useUTC=1;
    screen::draw(v);
    assert(!memcmp(plotted.data(),pixels+70*480,plotted.size()*sizeof(uint16_t)));
    v.options.useUTC=0;
  }
  screen::setupPage("BuoyWatch-ABCD","84729316","Ready for setup");
  save("setup.ppm");
  // Deterministic gestures through all pages, with no storage or networking.
  Touch touch;
  srand(42);
  for(int i=0;i<2500;++i) {
    int x=rand()%480,y=rand()%272;
    uint8_t report[]={0x81,0,uint8_t(x),uint8_t(x>>8),uint8_t(y),uint8_t(y>>8)};
    touch.update(report,i*500,v,false);
    report[0]=0x80;
    touch.update(report,i*500+150,v,false);
    assert(v.options.valid() && v.metric>=0 && v.metric<6 && v.graph>=0 && v.graph<4);
    screen::draw(v);
    screen::animate(v,i*.08f);
  }
  puts("2500 simulated taps and redraws passed");
}
