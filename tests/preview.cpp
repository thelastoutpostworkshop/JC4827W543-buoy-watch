// Render the firmware's exact RGB565 framebuffer using saved NOAA inputs.
#include "../Screen.h"
#include "../TouchCheck.h"
#include <cstdio>
#include <cstdlib>

static uint16_t pixels[screen::height*screen::width];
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

int main(int argc, char **argv) {
  if (argc != 4) return 1;
  static buoy::Catalog catalog;
  static buoy::History history;
  screen::View v{};
  uint32_t now=strtoul(argv[3],nullptr,10);
  for (int i=1;i<=2;++i) {
    FILE *f=fopen(argv[i],"r");
    if (!f) return 2;
    char s[1024];
    while (fgets(s,sizeof s,f)) {
      if (i==1) catalog.addLine(s);
      else history.addLine(s,catalog,now);
    }
    fclose(f);
  }
  screen::begin(pixels);
  screen::View offline{};
  offline.wifi="Offline";
  TouchCheck fallback{};
  fallback.run(offline,pixels);
  if (fallback.failures || fallback.live) return 3;
  history.summarize(now,v.feed.data);
  v.online=v.automatic=true;
  v.feed.status="Updated";
  TouchCheck check{};
  check.run(v,pixels);
  printf("Simulated GT911 input: %u checks, %u failures\n",check.checks,check.failures);
  if (check.failures) return 4;
  for (int i=0;i<buoy::Count;++i) {
    char name[32];
    v.metric=i;
    screen::draw(v);
    auto &r=v.feed.data.best[i];
    screen::ocean(2.5f,r.wave,r.period);
    snprintf(name,sizeof name,"buoy-%d.ppm",i);
    save(name);
  }
  v.detail=true;
  v.metric=0;
  screen::draw(v);
  save("detail.ppm");
  screen::setupPage("BuoyWatch-ABCD","DEMO12345678","Ready for setup");
  save("setup.ppm");
}
