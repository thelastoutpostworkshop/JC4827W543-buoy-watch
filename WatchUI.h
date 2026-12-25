#pragma once
// Included inside the renderer so all pages share the framebuffer, type and palette.
void watchSettings(const View &v) {
  bool alerts=v.page==Page::Alerts;
  const auto &o=v.options;
  header(alerts?"Alert limits":"More settings",alerts?"History >":"");
  const char *tabs[]={"Watch","Screen","System"};
  const char *watch[]={"Region","Cycle","Pinned","Alerts"};
  const char *screen[]={"Theme","Dim from","Until","Sleep after"};
  const char *system[]={"Device information","Network status","Touch accuracy","LCD colors"};
  const char *limits[]={"Waves >=","Wind >=","Pressure <=","Water >="};
  const char *themes[]={"Ocean Blue","Midnight","Amber","High Contrast"};
  if(alerts) {
    rect(0,217,480,55,blue);
    center(240,240,small,regions[o.region],mint);
    center(240,260,small,"Limits apply to regional extremes",muted);
  } else buttons(tabs,3,v.moreTab);
  for(int i=0;i<4;++i) {
    int cy=62+44*i;
    char s[24]{};
    if(i) rect(16,cy-22,448,1,blue);
    text(16,cy+6,body,alerts?limits[i]:!v.moreTab?watch[i]:v.moreTab==1?screen[i]:system[i],ink);
    if(alerts) {
      valueStr(s,o.threshold(i),i,o);
      settingArrows(cy,o.levels[i]?s:"Off");
      if(v.activeAlerts()&(1<<i)) disc(145,cy,4,gold);
    } else if(!v.moreTab) {
      if(!i) settingArrows(cy,regions[o.region]);
      if(i==1) {
        if(o.count) choices(cy,o.pinned[0]?-1:o.rotateSaved,"Leaders","Favorites");
        else center(311,cy+6,small,"Save a station to cycle favorites",muted);
      }
      if(i==2) {
        if(o.pinned[0]) {
          snprintf(s,sizeof s,"%s   /   Unpin",o.pinned);
          settingButton(160,cy,302,s);
        } else center(311,cy+6,small,"Pin from a station page",muted);
      }
      if(i==3) settingButton(160,cy,302,"Limits and history   >");
    } else if(v.moreTab==1) {
      if(!i) strcpy(s,themes[o.theme]);
      else if(i==3) {
        auto secs=o.sleepSeconds();
        if(secs) snprintf(s,sizeof s,secs>=60?"%u min":"%u sec",secs>=60?secs/60:secs);
        else strcpy(s,"Off");
      } else {
        int h=i==1?o.dimStart:o.dimEnd;
        if(h==24) strcpy(s,"Off");
        else if(o.hour12) snprintf(s,sizeof s,"%d %s local",(h+11)%12+1,h<12?"AM":"PM");
        else snprintf(s,sizeof s,"%02d:00 local",h);
      }
      settingArrows(cy,s);
    } else center(444,cy+6,body,">",mint);
  }
}
void device(const View &v) {
  bool net=v.page==Page::Network;
  header(net?"Network status":"Device information");
  const char *device[]={"BuoyWatch","Uptime","Free RAM","Free PSRAM","GT911","Panel errors","Last download"};
  const char *network[]={"Wi-Fi","Signal","Clock sync","NOAA buoys","Reports","Camera list","NHC systems"};
  char values[7][48]{},elapsed[24];
  age(elapsed,v.utc,v.feed.fetched);
  if(net) {
    snprintf(values[0],48,"%s",v.wifi);
    if(v.online) snprintf(values[1],48,"%d dBm",v.rssi);
    else strcpy(values[1],"--");
    strcpy(values[2],v.utc>=1704067200UL?"Synced":"Waiting");
    snprintf(values[3],48,"%s",v.feed.status?v.feed.status:"Starting");
    snprintf(values[4],48,"%d   /   %s%s",v.feed.data.reporting,v.feed.cached?"Cached ":"",elapsed);
    if(v.stations) {
      snprintf(values[5],48,"%d stations",v.stations->cameras.count);
      const auto &c=v.stations->cyclones;
      age(elapsed,v.utc,c.fetched);
      snprintf(values[6],48,"%s   /   %s",c.fault?"Retrying":c.fetched?"Updated":"Pending",elapsed);
    }
  } else {
    unsigned seconds=v.animMs/1000;
    snprintf(values[0],48,"%s",v.firmware);
    snprintf(values[1],48,"%u d  %02u h  %02u min  %02u s",seconds/86400,seconds/3600%24,seconds/60%60,seconds%60);
    snprintf(values[2],48,"%u KB",unsigned(v.heap/1024));
    snprintf(values[3],48,"%u KB",unsigned(v.psram/1024));
    strcpy(values[4],v.touchReady?"Connected":"Unavailable");
    snprintf(values[5],48,"%u",unsigned(v.touchErrors));
    snprintf(values[6],48,"%s%s",v.feed.cached?"Cached   /   ":"",elapsed);
  }
  for(int i=0;i<7;++i) {
    if(i%2) rect(0,40+i*33,480,33,blend(navy,blue,8));
    text(16,62+i*33,small,net?network[i]:device[i],muted);
    text(179,62+i*33,body,values[i],ink,467);
  }
}
void diagnostic(const View &v) {
  if(v.page==Page::ColorTest) {
    header("LCD   /   Tap to cycle");
    constexpr Color colors[]={0xf800,0x07e0,0x001f,0xffff,0};
    for(int i=0;i<5;++i) rect(96*i,40,96,232,colors[v.color?v.color-1:i]);
    return;
  }
  header("Tap each target");
  for(int i=0;i<5;++i) {
    int x=targetX[i],y=targetY[i];
    Color c=i==v.target?mint:blue;
    disc(x,y,22,c);disc(x,y,20,navy);
    rect(x-15,y,31,1,c);rect(x,y-15,1,31,c);
  }
  if(v.tx>=0) {
    char s[64];
    snprintf(s,sizeof s,"X %d   Y %d     /     %d px off center",v.tx,v.ty,v.miss);
    center(240,252,small,s,muted);
    disc(v.tx,v.ty,4,gold);
  } else center(240,252,small,"Start with the bright circle",muted);
}
void dated(char *out,uint32_t when,const Options &o) {
  char t[24],date[24];
  formatTime(t,when,o.useUTC?nullptr:&clockZones[o.zone],o.hour12,date);
  snprintf(out,56,"%s   %s",date,t);
}
void records(const View &v) {
  header("Personal records");
  center(240,60,small,"Worldwide since first live download",muted);
  for(int i=0;i<3;++i) {
    int y=67+i*65;
    rect(10,y,460,60,blue);
    text(22,y+24,body,titles[i],ink);
    if(!v.log || !v.log->records[i].id[0]) {
      text(22,y+47,small,"Waiting for observations",muted); continue;
    }
    auto &e=v.log->records[i];
    char a[56],b[24];
    dated(a,e.time,v.options);valueStr(b,e.value,i,v.options);
    text(22,y+47,small,e.id,accent[i]);
    text(108,y+47,small,a,muted);
    text(451-measure(body,b),y+25,body,b,accent[i]);
  }
}
void stormDetail(const View &v) {
  auto c=v.storm();
  header("NHC advisory");
  if(!c) {banner(131,"System no longer listed","Go back for the latest list");return;}
  char buf[112],wind[24],t[56];
  dated(t,c->timestamp,v.options);
  valueStr(wind,c->wind,Wind,v.options);
  snprintf(buf,sizeof buf,"%s   /   %s   /   %s",c->name,c->category,wind);
  text(15,65,body,buf,ink,470);
  snprintf(buf,sizeof buf,"%.1f%c  %.1f%c     %s",fabsf(c->lat),c->lat<0?'S':'N',fabsf(c->lon),c->lon<0?'W':'E',t);
  text(15,92,small,buf,muted);
  auto near=v.stormStations(*c);
  center(240,129,small,v.feed.cached?"Saved stations nearest the center":
    near.count?"Reporting buoys nearest the center":"Waiting for reporting buoys",mint);
  for(int i=0;i<3 && i<near.count;++i) {
    const auto &r=v.stations->rows[near.rows[i].index];
    StationTools::distanceLabel(buf,near.rows[i].km,v.options.units);
    int y=146+i*42;
    rect(8,y,464,39,blue);
    text(18,y+26,body,r.id,ink);
    text(112,y+25,small,r.name,muted,334);
    text(350,y+25,small,buf,gold);
  }
}
void watchList(const View &v) {
  bool events=v.page==Page::Events,storms=v.page==Page::Cyclones;
  auto c=v.stations?&v.stations->cyclones:nullptr;
  int size=events?(v.log?v.log->count:0):storms?(c?c->count:0):v.area.watchCount;
  char s[128],a[56],b[24];
  header(events?"Alert history":storms?"Tropical systems":"Storm Watch");
  if(events) strcpy(s,"Last 16 threshold crossings");
  else if(storms) {
    age(b,v.utc,c?c->fetched:0);
    snprintf(s,sizeof s,"NOAA NHC   /   %s%s",!v.online?"Offline   /   ":c && c->fault?"Retrying   /   ":"",b);
  } else snprintf(s,sizeof s,"%s   /   Hourly changes   /   %s",regions[v.options.region],
                  v.feed.cached?"Cached":"Observations only");
  center(240,61,small,s,muted);
  if(!size) {
    if(events) banner(132,"No crossings recorded","Set limits under Alerts");
    else if(storms) {
      if(c && c->fetched && !c->fault && v.online) banner(132,"No active systems listed","Last successful NHC check");
      else banner(132,"No current advisory data",v.online?"Waiting for NOAA NHC":"Reconnect to Wi-Fi");
    } else banner(132,"No rapid changes found","Requires comparable reports 20 to 119 minutes apart");
    return;
  }
  for(int j=0;j<4 && j+v.offset<size;++j) {
    int i=j+v.offset,y=70+40*j;
    if(!(j%2)) rect(0,y,480,40,blue);
    if(events) {
      auto &e=v.log->events[i];
      dated(a,e.time,v.options);valueStr(b,e.value,e.metric,v.options);
      snprintf(s,sizeof s,"%s   /   %s    %s",e.id,nav[e.metric],b);
      text(15,y+17,small,s,ink);text(15,y+34,small,a,muted);
      text(344,y+25,small,regions[e.region],mint);
    } else if(storms) {
      auto &r=c->rows[i];
      text(15,y+26,body,r.name,ink,174);
      text(182,y+25,small,r.category,mint,346);
      valueStr(s,r.wind,Wind,v.options);
      text(467-measure(small,s),y+25,small,s,ink);
    } else {
      auto &r=v.stations->rows[v.area.watch[i]];
      text(15,y+26,body,r.id,ink);
      int x=103;
      for(int m=0;m<3;++m) {
        float rate=hourly(r,m);
        if(!(m==Pressure?rate<=-2:rate>=(m==Wind?3:.5f))) continue;
        valueStr(a,rate,m,v.options);
        snprintf(s,sizeof s,"%s%s",rate>0?"+":"",a);
        x=text(x,y+25,small,s,m==Pressure?gold:mint)+13;
      }
    }
  }
  rect(0,230,480,42,blue);
  snprintf(s,sizeof s,"%d of %d",v.offset/4+1,(size+3)/4);
  center(240,257,small,s,muted);
  if(v.offset) text(14,257,small,"< Previous",mint);
  if(v.offset+4<size) text(409,257,small,"Next >",mint);
}
void watchTools(const View &v) {
  switch(v.page) {
    case Page::MoreSettings:case Page::Alerts:watchSettings(v);break;
    case Page::Device:case Page::Network:device(v);break;
    case Page::TouchTest:case Page::ColorTest:diagnostic(v);break;
    case Page::Records:records(v);break;
    case Page::StormDetail:stormDetail(v);break;
    default:watchList(v);break;
  }
}
