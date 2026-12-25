#pragma once
// Included inside the screen renderer. All hit regions are in StationTools.h.
void toolRow(const View &v,const Reading &r,int y,int end) {
  int x=text(14,y,body,r.id,v.options.slot(r.id)>=0?gold:mint);
  char location[40];
  snprintf(location,sizeof location,"%.2f%c   %.2f%c",fabsf(r.lat),r.lat<0?'S':'N',
           fabsf(r.lon),r.lon<0?'W':'E');
  text(std::max(104,x+10),y,small,strcmp(r.name,r.id)?r.name:location,ink,end);
}

void toolSearch(const View &v) {
  bool compare=v.page==Page::Compare;
  const auto &q=compare?v.tools.picker:v.tools.search;
  StationTools::Results hits(v.stations,q,compare?v.id:nullptr);
  char s[56];
  if (!*q.term) {
    if (compare) snprintf(s,sizeof s,"Compare %s with...",v.id);
    else strcpy(s,"Find by name or ID");
    header(s);
  } else {
    header("","Clear");
    const char *tail=q.term;
    while (*tail && measure(body,tail)>239) ++tail;
    int x=text(109,27,body,tail,ink);
    rect(x+3,10,2,20,mint);
  }
  if (!hits.count) {
    center(203,72,body,v.stations && v.stations->count ? "No matching buoys":"No recent reports",gold);
    center(203,94,small,"Search reporting stations by name or ID",muted);
  }
  for (int i=0;i<2;++i) {
    int y=40+36*i;
    if (hits.rows[i]) {
      if (i) rect(0,y,406,36,blend(navy,blue,8));
      toolRow(v,*hits.rows[i],y+24,378);
      text(387,y+24,body,">",mint);
    }
    bool enabled=i?(hits.page+1)*2<hits.count:hits.page>0;
    rect(409,y+1,69,34,enabled?blue:navy);
    if (enabled) center(443,y+23,small,i?"Next":"Prev",mint);
  }
  for (int row=0;row<4;++row) {
    for (int col=0;col<10;++col) {
      char c=StationTools::key(row,col);
      char key[]={c,0};
      const int x=col*48, y=112+row*40;
      const int w=c=='<'?96:48;
      rect(x+2,y+2,w-4,36,c=='<'?blend(blue,mint,2):row?blue:blend(blue,muted,1));
      if (c==' ') {
        rect(x+12,y+22,24,2,mint);
        rect(x+12,y+17,2,6,mint);
        rect(x+34,y+17,2,6,mint);
      } else center(x+w/2,y+27,body,c=='<'?"Delete":key,c=='<'?mint:ink);
      if (c=='<') break;
    }
  }
}

void toolNearby(const View &v) {
  const auto &o=v.options;
  header("Nearby",o.homeSet?"Edit home":"Set home");
  if (!o.homeSet) {
    center(240,93,title,"Find nearby buoys",ink);
    center(240,125,small,"Enter a latitude and longitude in decimal degrees.",muted);
    center(240,148,small,"Your location stays on the board.",muted);
    settingButton(119,199,242,"Set home",true);
    return;
  }
  char s[72];
  snprintf(s,sizeof s,"Home   %.4f%c   %.4f%c",fabsf(o.homeLat),o.homeLat<0?'S':'N',
           fabsf(o.homeLon),o.homeLon<0?'W':'E');
  text(14,61,small,s,muted);
  StationTools::NearList list(v.stations,o);
  if (!list.count) {banner(139,"No recent reports","Waiting for buoy observations");return;}
  int page=list.page(v.tools.nearbyPage);
  snprintf(s,sizeof s,"Nearest %d",list.count);
  text(465-measure(small,s),61,small,s,mint);
  for (int i=0;i<4 && page*4+i<list.count;++i) {
    auto &item=list.rows[page*4+i];
    int y=70+i*40;
    if (!(i%2)) rect(0,y,480,40,blend(navy,blue,11));
    toolRow(v,v.stations->rows[item.index],y+26,353);
    StationTools::distanceLabel(s,item.km,o.units);
    text(465-measure(body,s),y+26,body,s,ink);
  }
  rect(0,230,480,42,blue);
  snprintf(s,sizeof s,"%d of %d",page+1,(list.count+3)/4);
  center(240,257,small,s,muted);
  if (page) text(14,257,small,"< Previous",mint);
  if ((page+1)*4<list.count) text(409,257,small,"Next >",mint);
}

void toolLocation(const View &v) {
  const auto &t=v.tools;
  header("Home location",!v.options.homeSet?"":t.confirmClear?"Confirm":"Clear");
  for (int i=0;i<2;++i) {
    const int y=40+i*66;
    bool active=i==t.field;
    rect(8,y+4,156,59,active?blend(blue,mint,2):blue);
    if(active) rect(8,y+4,3,59,mint);
    text(19,y+24,small,i?"Longitude":"Latitude",active?mint:muted);
    int end=text(19,y+50,body,t.coord[i][0]?t.coord[i]:"--",ink);
    if (active) rect(end+3,y+32,2,20,mint);
    const char *hemi=i?(t.negative[i]?"W":"E"):(t.negative[i]?"S":"N");
    settingButton(173,y+35,62,hemi);
  }
  bool lat=t.validCoord(0), lon=t.validCoord(1);
  if (t.confirmClear) {
    center(122,194,small,"Remove saved home?",gold);
    center(122,213,small,"Tap Confirm to clear.",gold);
  } else if ((!lat && *t.coord[0]) || (!lon && *t.coord[1])) {
    center(122,193,small,"Latitude 0 to 90",gold);
    center(122,212,small,"Longitude 0 to 180",gold);
  } else {
    center(122,192,small,"Tap a field to edit",muted);
    center(122,212,small,"Tap N/S or E/W to switch",muted);
  }
  settingButton(9,245,226,"Save home",lat && lon);
  for (int i=0;i<12;++i) {
    int x=246+i%3*78,y=40+(i/3)*58;
    char key[]={"123456789.0<"[i],0};
    rect(x+2,y+2,74,54,blue);
    center(x+39,y+36,body,i==11?"Del":key,i==11?mint:ink);
  }
}

void toolCompare(const View &v) {
  header("Compare","Change");
  const char *ids[]={v.id,v.tools.second};
  const char *fields[]={"Wave height","Peak period","Wind","Gust","Water","Pressure","Report"};
  for (int i=0;i<7;++i) {
    if (!(i%2)) rect(0,90+i*26,480,26,blend(navy,blue,11));
    text(13,109+i*26,small,fields[i],muted);
  }
  for (int col=0;col<2;++col) {
    int x=199+col*184;
    Color color=col?gold:mint;
    const auto *r=v.stations?v.stations->find(ids[col]):nullptr;
    center(x,61,body,ids[col],color);
    if (!r) {center(x,82,small,"No report",muted); continue;}
    if (strcmp(r->name,r->id)) {
      int start=x-std::min(83,measure(small,r->name)/2);
      text(start,81,small,r->name,muted,x+84);
    }
    char s[32];
    const float vals[]={r->wave,r->period,r->wind,r->gust,r->water,r->pressure};
    constexpr int m[]={Waves,-1,Wind,Wind,Cold,Pressure};
    for (int i=0;i<6;++i) {
      if (m[i]>=0) valueStr(s,vals[i],m[i],v.options);
      else if (isfinite(vals[i])) snprintf(s,sizeof s,"%.1f s",vals[i]);
      else strcpy(s,"--");
      center(x,109+i*26,body,s,i==0?color:ink);
    }
    clockLabel(s,r->timestamp,v.options);
    center(x,265,small,s,muted);
  }
}

void toolCompass(const View &v) {
  char s[64];
  snprintf(s,sizeof s,"Wind   %s",v.id);
  header(s);
  const auto *r=v.selected();
  if(!r) {banner(134,"No recent observation","Try a reporting station");return;}
  const Color lilac=accent[Wind];
  constexpr int cx=118,cy=155;
  constexpr float rad=0.01745329252f;
  disc(cx,cy,104,blue); disc(cx,cy,102,blend(navy,blue,8));
  for (int d=0;d<360;d+=5) {
    float x=sinf(d*rad),y=-cosf(d*rad);
    int inner=d%45==0?86:d%15==0?90:95;
    line(cx+int(x*inner),cy+int(y*inner),cx+int(x*98),cy+int(y*98),
         d%45==0?ink:blend(blue,muted,8));
  }
  center(cx,cy-63,body,"N",ink);center(cx,cy+77,body,"S",ink);
  center(cx+72,cy+6,body,"E",ink);center(cx-72,cy+6,body,"W",ink);
  if (isfinite(r->direction)) {
    // NOAA directions are measured clockwise from true north and identify
    // where the wind originates. The bright pointer faces the source.
    float x=sinf(r->direction*rad), y=-cosf(r->direction*rad);
    // Streamlines move away from this bearing. The fixed pointer remains
    // readable in still mode and when the station has no measured speed.
    if (!v.options.reducedMotion && isfinite(r->wind) && r->wind>0) {
      const unsigned cycle=unsigned(2900.f-75*std::min(22.f,r->wind));
      for (int j=0;j<4;++j) {
        int across=j<2?18+12*j:6-12*j;
        float phase=float((v.animMs+j*627U)%cycle)/cycle;
        float span=(j%2)?40.f:48.f;
        for (int i=0;i<12;++i) {
          float d=span-(span*2+22)*phase+2*i;
          if (fabsf(d)>span) continue;
          Color tail=blend(blue,mint,13-i);
          disc(cx+int(d*x+across*y),cy+int(d*y-across*x),i?1:2,tail);
        }
      }
    }
    for (int i=-10;i<=10;++i) {
      int u=cx+int(y*i), w=cy-int(x*i);
      line(u,w,cx-int(42*x),cy-int(42*y),blend(blue,muted,7));
      line(u,w,cx+int(56*x),cy+int(56*y),lilac);
    }
    disc(cx+int(95*x),cy+int(95*y),4,lilac);
    disc(cx,cy,8,navy); disc(cx,cy,4,ink);
    const char *dirs[]={"N","NNE","NE","ENE","E","ESE","SE","SSE",
                        "S","SSW","SW","WSW","W","WNW","NW","NNW"};
    snprintf(s,sizeof s,"%s   %d deg",dirs[int(r->direction/22.5f+.5f)%16],int(r->direction+.5f));
  } else {
    center(cx,cy+7,body,"--",muted);
    strcpy(s,"Unavailable");
  }
  text(246,68,small,"Wind from",muted);
  text(246,99,title,s,lilac);
  rect(246,111,218,1,blue);
  text(246,136,small,"Sustained",muted);
  valueStr(s,r->wind,Wind,v.options);
  text(246,163,title,s,ink);
  text(246,192,small,"Peak gust",muted);
  valueStr(s,r->gust,Wind,v.options);
  text(246,219,title,s,ink);
  clockLabel(s,r->timestamp,v.options);
  text(246,249,small,s,muted);
}

void stationTools(const View &v) {
  switch(v.page) {
    case Page::Nearby: toolNearby(v); break;
    case Page::Location: toolLocation(v); break;
    case Page::Compass: toolCompass(v); break;
    case Page::Compare:
      if (v.tools.second[0]) toolCompare(v);
      else toolSearch(v);
      break;
    case Page::Search: toolSearch(v); break;
    default: break;
  }
}
