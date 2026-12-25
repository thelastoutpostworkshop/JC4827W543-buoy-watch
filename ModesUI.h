#pragma once
// Full-screen views share the scene renderer and the normal unit and time labels.
void cinema(const View &v) {
  const auto *r=v.current();
  const auto &o=v.options;
  bool found=r && r->id[0];
  static const Reading idle={"","",NAN,NAN,NAN,NAN,NAN,NAN,NAN,NAN,0,0,NAN,NAN,{NAN,NAN,NAN,NAN},{}};
  ::ocean::draw(frame,0,height,o.reducedMotion?0.f:v.animMs*.001f,found?*r:idle,v.utc);
  if(!v.overlays) return;
  // Fade the scene towards the edges so text stays legible in daylight.
  for(int y=0;y<height;++y) {
    int k=std::min(13,std::max((66-y)/4,(y-158)/6));
    if(k<=0) continue;
    Color *row=frame+y*width;
    for(int x=0;x<width;++x) row[x]=blend(row[x],rgb(0x02111f),k);
  }
  int m=v.metric;
  center(44,27,small,"< Back",mint);
  center(240,27,body,found?r->id:"BuoyWatch",ink);
  center(430,27,small,o.automatic?"AUTO":"HOLD",mint);
  if(!found) {
    text(18,218,body,"No recent reading",ink);
    text(18,248,small,"Swipe for another metric",mint);
    return;
  }
  char s[40];
  float value=metricValue(*r,m);
  if(isfinite(value))
    snprintf(s,sizeof s,m==Pressure && o.units?"%.2f":"%.1f",o.displayValue(value,m));
  else strcpy(s,"--");
  const bool temp=m==Cold || m==Warm;
  const char *label=o.pinned[0] || v.favorites() ? (temp?"Water temperature":nav[m]) : titles[m];
  text(17,203,small,label,accent[m]);
  int end=text(13,254,measure(number,s)>207?compact:number,s,ink);
  if(temp) {disc(end+10,239,3,accent[m]);disc(end+10,239,1,navy);}
  text(end+(temp?17:7),253,body,o.unit(m),accent[m]);
  const char *state=v.feed.cached?"Cached":!v.online?"Offline":v.feed.fault?"Retrying":nullptr;
  const char *place=state?state:r->name;
  text(std::max(272,462-measure(small,place)),226,small,place,state?gold:ink,464);
  clockLabel(s,metricTime(*r,m),o);
  text(462-measure(body,s),253,body,s,ink);
}

void alertSound(const View &v) {
  const auto &o=v.options;
  header("Alert sounds");
  text(16,68,body,"Sound alerts",ink);
  choices(62,o.audible?0:1,"On","Off");
  for(int i=1;i<=2;++i) {
    int cy=62+44*i;
    rect(16,cy-22,448,1,blue);
    text(16,cy+6,body,i==1?"Quiet from":"Until",ink);
    int h=i==1?o.quietStart:o.quietEnd;
    char s[24];
    if(h==24) strcpy(s,"Off");
    else if(o.hour12) snprintf(s,sizeof s,"%d %s local",(h+11)%12+1,h<12?"AM":"PM");
    else snprintf(s,sizeof s,"%02d:00 local",h);
    settingArrows(cy,s);
  }
  const char *cues[]={"Waves","Wind","Pressure","Warm water","Hurricane"};
  rect(16,172,448,1,blue);
  text(16,200,body,"Preview",ink);
  settingArrows(194,cues[v.cue]);
  rect(0,217,480,55,blue);
  text(16,250,small,o.quietStart==o.quietEnd?"Quiet all day":clockZones[o.zone].name,muted);
  const char *action=!v.speakerReady?"Audio unavailable":!o.volume?"Speaker muted":
                     v.playing?"Stop sound":"Play preview";
  center(311,251,body,action,v.speakerReady && o.volume?mint:muted);
}

void webScreen(const View &v) {
  header("Web dashboard");
  if(!v.options.web) banner(113,"Dashboard is off","Turn it on to share buoy readings on your Wi-Fi.");
  else if(v.webError) banner(113,"Dashboard unavailable","Check device memory and restart.");
  else if(!*v.dashboardUrl) banner(113,v.online?"Starting dashboard":"Waiting for Wi-Fi",
                                    "Connect the display to your home network.");
  else {
    text(16,79,body,"Open on your Wi-Fi",mint);
    text(16,109,small,"Scan the code or visit",ink);
    text(16,135,small,v.dashboardUrl,ink);
    text(16,177,small,"Anyone on this network",muted);
    text(16,197,small,"can view the readings.",muted);
    if(v.qr && v.qrSize>0) {
      int k=166/(v.qrSize+8),side=k*(v.qrSize+8),x0=378-side/2,y0=128-side/2;
      rect(x0,y0,side,side,0xffff);
      for(int y=0;y<v.qrSize;++y) for(int x=0;x<v.qrSize;++x)
        if(v.qr[y*v.qrSize+x]) rect(x0+k*(x+4),y0+k*(y+4),k,k,0);
    }
  }
  rect(16,217,448,1,blue);
  text(16,250,body,"Read-only",ink);
  choices(244,v.options.web?0:1,"On","Off");
}
