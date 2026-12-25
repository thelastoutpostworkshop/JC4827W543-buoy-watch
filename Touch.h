#pragma once
#include "Screen.h"

// No hardware effects here. Simulated and physical reports take the same path.
struct Touch {
  using View = screen::View;
  using Page = screen::Page;
  using SettingsTab = screen::SettingsTab;
  enum Result { None, Repaint, Setup, Cancel, Save, Load, TestSound, Replay, Silence, TestAlert };
  bool down=false, consumed=false, setupContact=false;
  uint32_t started=0;
  int x0=0,y0=0,x=0,y=0;

  static void select(View &v,int index) {
    v.metric=(index+buoy::Count)%buoy::Count;
    v.page=Page::Home;
    v.offset=0;
  }
  static void point(View &v,const char *id) {
    if (id && id!=v.id) {
      char copy[12]={};
      strncpy(copy,id,sizeof(copy)-1);
      memcpy(v.id,copy,sizeof(copy));
    }
  }
  static void station(View &v,const char *id) {
    if (!id || !*id) return;
    point(v,id);
    v.origin=v.page;
    v.page=Page::Station;
  }
  static Result openExtra(View &v,Page p) {
    v.parent=v.page;
    v.page=p;
    v.photoX=0;
    v.graph=v.metric==buoy::Wind ? 1 : v.metric==buoy::Pressure ? 3 :
            (v.metric==buoy::Cold || v.metric==buoy::Warm) ? 2 : 0;
    return p==Page::Scene ? Repaint : Load;
  }
  static void back(View &v) {
    switch(v.page) {
      case Page::About:v.page=v.aboutOrigin;break;
      case Page::AlertSound:v.page=v.soundOrigin;break;
      case Page::Settings: v.page=v.settingsOrigin;break;
      case Page::Station: v.page=v.origin;break;
      case Page::Trend: case Page::Scene: case Page::Photo: v.slideShow=false; v.page=v.parent; break;
      case Page::Menu: if(v.menuMore) v.menuMore=false; else v.page=Page::Home; break;
      case Page::Location:v.page=Page::Nearby;break;
      case Page::Compass:case Page::Compare:v.page=Page::Station;break;
      case Page::StormDetail:v.page=Page::Cyclones;break;
      case Page::Events:v.page=Page::Alerts;break;
      case Page::Alerts:v.page=v.alertOrigin;break;
      case Page::MoreSettings:v.page=Page::Settings;break;
      case Page::Device:case Page::Network:case Page::TouchTest:case Page::ColorTest:
        v.page=Page::MoreSettings;break;
      default: v.page=Page::Menu; break;
    }
    if ((v.page==Page::Saved || v.page==Page::Top || v.page==Page::Cams) &&
        v.offset>=v.listSize()) v.offset=0;
    if((v.page==Page::StormWatch && v.offset>=v.area.watchCount) ||
       (v.page==Page::Cyclones && (!v.stations || v.offset>=v.stations->cyclones.count)))
      v.offset=0;
  }
  static Result saveStation(View &v) {
    if (v.options.toggle(v.id)) {
      if(!v.options.count) v.options.rotateSaved=0;
      return Save;
    }
    return Repaint;
  }
  static Result openSettings(View &v) {
    v.settingsOrigin=v.page;
    v.settingsTab=SettingsTab::General;
    v.page=Page::Settings;
    return Repaint;
  }
  static Result choose(uint8_t &setting,int value) {
    if (setting==value) return Repaint;
    setting=value;
    return Save;
  }
  static Result about(View &v) {
    v.aboutOrigin=v.page;
    v.page=Page::About;
    return Repaint;
  }
  Result updateSetting(View &v,uint32_t now) const {
    const int row=screen::settingRow(y);
    if (row==4) {
      v.settingsTab=static_cast<SettingsTab>(x/(screen::width/4));
      return Repaint;
    }
    if(v.settingsTab==SettingsTab::Sound) {
      auto &o=v.options;
      if(row==0) {
        if(x<screen::settingsLeft) return Repaint;
        if(x<230) return o.volume?choose(o.volume,o.volume-1):Repaint;
        if(x>=392) return o.volume<10?choose(o.volume,o.volume+1):Repaint;
        return choose(o.volume,(x-230)*10/162+1);
      }
      if(row==1) return x<158?Repaint:choose(o.intro,x<311);
      if(row==2) {
        if(x<240) return !v.speakerReady || !o.volume?Repaint:v.playing?Silence:TestSound;
        v.startIntro(now);
        return Replay;
      }
      if(x<240) {v.soundOrigin=v.page;v.page=Page::AlertSound;return Repaint;}
      return about(v);
    }
    const bool general=v.settingsTab==SettingsTab::General;
    if (general && row==3)
      return screen::settingRow(y0)==3 && abs(x-x0)<24 ? Setup : Repaint;
    if (x<screen::settingsLeft) return Repaint;
    auto &o=v.options;
    constexpr int mid=(screen::settingsLeft+screen::settingsRight)/2;
    constexpr int third=(screen::settingsRight-screen::settingsLeft)/3;
    if (general && row==0) return choose(o.units,x>=mid);
    if (general && row==1)
      return choose(o.windMode,x<screen::settingsLeft+third?0:x<screen::settingsLeft+2*third?1:2);
    if (v.settingsTab==SettingsTab::Display && row==3) return choose(o.reducedMotion,x>=mid);
    if (v.settingsTab==SettingsTab::Time && row==0) return choose(o.useUTC,x>=mid);
    if (v.settingsTab==SettingsTab::Time && row==2) return choose(o.hour12,x<mid);
    if (x>=screen::settingsLeft+76 && x<screen::settingsRight-76) return Repaint;
    const int step=x<mid?-1:1;
    if (v.settingsTab==SettingsTab::Time) {
      if (row!=1) return Repaint;
      o.zone=(o.zone+zoneCount+step)%zoneCount;
    }
    else if (general) o.refresh=(o.refresh+step+5)%5;
    else if (row==0) o.brightness=(o.brightness+step+5)%5;
    else if (row==2) o.startMetric=(o.startMetric+step+buoy::Count)%buoy::Count;
    else if (!o.automatic) {o.rotation=step>0?0:4;o.automatic=1;}
    else if ((step<0 && o.rotation==0)||(step>0 && o.rotation==4)) o.automatic=0;
    else o.rotation+=step;
    return Save;
  }
  Result moreSettings(View &v) const {
    int row=screen::settingRow(y),step=x<311?-1:1;
    if(row==4) {v.moreTab=x/160;return Repaint;}
    auto &o=v.options;
    if(v.moreTab==2) {
      constexpr Page pages[]={Page::Device,Page::Network,Page::TouchTest,Page::ColorTest};
      v.color=v.target=v.miss=0;
      v.tx=v.ty=-1;
      v.page=pages[row];
      return Repaint;
    }
    if(v.moreTab==0 && row>0) {
      if(row==1 && x>=158 && (x<311 || o.count)) {
        o.pinned[0]=0;
        o.rotateSaved=x>=311;return Save;
      }
      if(row==2 && o.pinned[0]) {o.pinned[0]=0;return Save;}
      if(row==3) {v.page=Page::Alerts;v.alertOrigin=Page::MoreSettings;}
      return Repaint;
    }
    if(x<158 || (x>=234 && x<388)) return Repaint;
    if(!v.moreTab) {
      o.region=(o.region+step+buoy::regionCount)%buoy::regionCount;
      v.reindex();
    } else if(!row) o.theme=(o.theme+step+4)%4;
    else if(row==1) o.dimStart=(o.dimStart+step+25)%25;
    else if(row==2) o.dimEnd=(o.dimEnd+step+24)%24;
    else o.sleep=(o.sleep+step+6)%6;
    return Save;
  }
  Result update(const uint8_t *report,uint32_t now,View &v,bool inSetup) {
    if (!(report[0]&0x80)) return None;
    const int points=report[0]&15;
    // One action per contact. In particular, releasing Cancel must not also
    // select the dashboard tab underneath it or reopen a network dialog.
    if (consumed) {
      if (!points) consumed=down=false;
      return None;
    }
    if (v.asleep && points) {
      v.asleep=false;
      down=consumed=true;
      return Repaint;
    }
    if (points==1) {
      int px=report[2]+report[3]*256,py=report[4]+report[5]*256;
      if (px>=480 || py>=272) {down=false; consumed=true; return None;}
      if (!down) {
        x=x0=px; y=y0=py; started=now; down=true;
        if(v.page==Page::Intro) {
          consumed=true;
          v.page=v.introOrigin;
          return Silence;
        }
        setupContact=inSetup;
        if (inSetup) {
          if (x>=screen::cancelLeft && y>=screen::cancelTop) {
            consumed=true;
            return Cancel;
          }
          return None;
        }
        // Direct controls act on the first sample. Keep the body of a
        // scrollable view available for swipes, and the title for a hold.
        const bool immediate=y<40 ? x<100 || x>=370 :
          (v.page==Page::Home && y>=screen::seaBottom) || v.page==Page::Menu ||
          (v.page==Page::Settings && (v.settingsTab!=SettingsTab::General || screen::settingRow(y)!=3)) ||
          (v.page==Page::Station && y>=177) ||
          ((v.page==Page::Search || v.page==Page::Compare) && y>=112) ||
          v.page==Page::MoreSettings || v.page==Page::Alerts || v.page==Page::Location ||
          v.page==Page::TouchTest || v.page==Page::ColorTest ||
          v.page==Page::Web || v.page==Page::AlertSound ||
          (v.page==Page::Map && y>=232) ||
          (v.page==Page::Trend && y>=222) ||
          ((v.page==Page::Cams || v.page==Page::Saved || v.page==Page::Top) && y>=230);
        if (immediate) {
          consumed=true;
          return act(now,v);
        }
        return None;
      }
      int dx=px-x,dy=py-y;
      x=px;y=py;
      if (setupContact || inSetup || y0<40) return None;
      if(v.page==Page::Globe && x0<240 && abs(x-x0)>4) {
        v.globe.drag(dx);return Repaint;
      }
      if(y0>=232) return None;
      if (v.page==Page::Map && (abs(x-x0)>4 || abs(y-y0)>4)) {
        v.map.pan(dx,dy);
        return Repaint;
      }
      if (v.page==Page::Photo && v.loaded() && v.extra->pixels && dx) {
        v.photoX-=dx;
        if(v.photoX>v.extra->width-480) v.photoX=v.extra->width-480;
        if(v.photoX<0) v.photoX=0;
        return Repaint;
      }
      return None;
    }
    bool released=down && !points && !setupContact && !inSetup;
    down=false;
    consumed=points!=0;
    return released ? act(now,v) : None;
  }
private:
  Result act(uint32_t now,View &v) {
    const int dx=x-x0,dy=y-y0;
    const bool swipe=abs(dx)>=52 && abs(dx)>abs(dy);
    const int step=dx<0?1:-1;
    if (abs(dx)<16 && abs(dy)<16 && now-started>=1200 && y0<40 && x0>=100 && x0<370)
      return Setup;
    if(v.page==Page::Cinema) {
      if(swipe) {v.metric=(v.metric+step+buoy::Count)%buoy::Count;v.overlays=true;}
      else if(!v.overlays) v.overlays=true;
      else if(y<40 && x<94) back(v);
      else if(y<40 && x>=370) {v.options.automatic=!v.options.automatic;return Save;}
      else v.overlays=false;
      return Repaint;
    }
    if (v.page==Page::Home) {
      auto winner=v.current();
      if (swipe) select(v,v.metric+step);
      else if (y>=screen::seaBottom) select(v,x/80);
      else if (y<40) {
        if(x>=screen::gearLeft) return openSettings(v);
        if(x>=370) {v.options.automatic=!v.options.automatic;return Save;}
        if(x>=159 && x<255 && v.activeAlerts()) {
          v.alertOrigin=Page::Home;v.page=Page::Alerts;return Repaint;
        }
        v.menuMore=false;v.page=Page::Menu;
      } else if (!v.online && !v.feed.data.reporting && y>=65 && y<screen::seaTop &&
                 x>=80 && x<400) return Setup;
      else if (winner && winner->id[0]) {
        if(y>=screen::seaTop) {point(v,winner->id);return openExtra(v,Page::Scene);}
        if(x>=247) {point(v,winner->id);v.page=Page::Map;v.map=buoy::Map{};}
        else station(v,winner->id);
      }
      return Repaint;
    }
    if(v.page>=Page::Search && v.page<=Page::Compass) {
      if(y<40 && y0<40 && x<94) {back(v);return Repaint;}
      int action=toolsTap(v,x,y,dx,dy);
      if(action==2) station(v,v.id);
      if(action==3) back(v);
      return action==1 ? Save:Repaint;
    }
    if (y0<40 && y<40) {
      if(x<94) back(v);
      else if(x>=370) {
        if(v.page==Page::Globe) v.globe.toggle(v.options.reducedMotion);
        if(v.page==Page::Settings) {v.moreTab=0;v.page=Page::MoreSettings;}
        if(v.page==Page::Alerts) {v.page=Page::Events;v.offset=0;}
        if(v.page==Page::Saved && v.options.count) {
          v.options.rotateSaved=!v.options.rotateSaved;
          v.options.pinned[0]=0;
          v.favorite=0;v.reindex();v.menuMore=false;
          if(v.options.rotateSaved) v.options.automatic=1;
          select(v,v.metric);return Save;
        }
        if(v.page==Page::Cams && v.listSize()) {
          v.slideIndex=v.offset;v.slideShow=true;
          point(v,v.listId(v.slideIndex));return openExtra(v,Page::Photo);
        }
        if(v.page==Page::Photo && v.slideShow) {v.slideShow=false;return Repaint;}
        if(v.page==Page::Station) return saveStation(v);
        if(v.page==Page::Trend || v.page==Page::Photo) return Load;
        if(v.page==Page::Map) v.map=buoy::Map{};
        if(v.page==Page::Top) {v.metric=(v.metric+1)%buoy::Count;v.offset=0;}
        if(v.page==Page::Menu) {
          if(!v.menuMore) return about(v);
          v.page=Page::Home;v.menuMore=false;
        }
        if(v.page==Page::About) {v.startIntro(now);return Replay;}
      }
      else if(v.page==Page::Map) v.mapMetric=(v.mapMetric+1)%4;
      return Repaint;
    }
    if (y<40) return None;
    switch(v.page) {
      case Page::Menu: {
        if(!v.menuMore && y>=screen::seaBottom) {
          constexpr Page shortcuts[]={Page::Cinema,Page::Globe,Page::Daily,Page::Web};
          v.page=shortcuts[x/120]; v.overlays=true;v.offset=0;
          if(v.page==Page::Globe) v.globe=buoy::Globe{};
          return Repaint;
        }
        constexpr Page pages[]={Page::Map,Page::Top,Page::Saved,Page::Cams,Page::Settings,Page::Menu,
          Page::Search,Page::Nearby,Page::StormWatch,Page::Cyclones,Page::Alerts,Page::Records};
        const Page target=pages[(v.menuMore?6:0)+((y-40)*3/(v.menuMore?232:177))*2+x/240];
        if(target==Page::Menu) {v.menuMore=true;return Repaint;}
        if(target==Page::Search || target==Page::Nearby) v.tools=StationTools{};
        if(target==Page::Alerts) v.alertOrigin=Page::Menu;
        if (target==Page::Settings) return openSettings(v);
        v.page=target;
        v.offset=0;
        if (v.page==Page::Map) {v.map=buoy::Map{}; v.id[0]=0;}
        break;
      }
      case Page::Globe:
        if(abs(dx)<=5 && abs(dy)<=8) {
          auto *r=v.globe.pick(v,x,y);
          if(r) station(v,r->id);
        }
        break;
      case Page::Daily:
        if(v.daily) station(v,v.daily->stationAt(y));
        break;
      case Page::Web:
        if(y>=217 && x>=158) return choose(v.options.web,x<311);
        break;
      case Page::AlertSound: {
        int row=screen::settingRow(y);
        auto &o=v.options;
        if(row==4) return v.playing?Silence:o.volume && v.speakerReady?TestAlert:Repaint;
        if(x<158) break;
        if(row==0) return choose(o.audible,x<311);
        if(x>=234 && x<388) break;
        int dir=x<311?-1:1;
        if(row==1) return choose(o.quietStart,(o.quietStart+dir+25)%25);
        if(row==2) return choose(o.quietEnd,(o.quietEnd+dir+24)%24);
        v.cue=(v.cue+dir+5)%5;
        break;
      }
      case Page::Map: {
        if (abs(dx)>8 || abs(dy)>8) return Repaint;
        if (y>=232) {
          if (x<68 || x>=412) {
            if (x>=412 && v.map.zoom==0 && v.selected()) {
              v.map.lon=v.selected()->lon;
              v.map.lat=v.selected()->lat;
            }
            v.map.changeZoom(x<68?-1:1);
          } else if(v.selected()) station(v,v.id);
        } else if(v.stations) {
          const auto *r=v.selected();
          int hit=v.map.nearest(*v.stations,x,y,r ? int(r-v.stations->rows) : -1,v.options.region);
          if(hit>=0) point(v,v.stations->rows[hit].id);
          else v.id[0]=0;
        }
        break;
      }
      case Page::Top: case Page::Cams: case Page::Saved: {
        if(swipe && v.page==Page::Top) {
          v.metric=(v.metric+step+buoy::Count)%buoy::Count;
          v.offset=0;
        } else if (y>=230 || abs(dy)>40 || swipe) {
          int delta=abs(dy)>40 ? (dy<0?1:-1) : swipe?step:x<240?-1:1;
          if (v.offset+5*delta>=0 && v.offset+5*delta<v.listSize()) v.offset+=5*delta;
        } else {
          auto id=v.listId(v.offset+(y-40)/38);
          if (!id) break;
          if(v.page==Page::Cams) {point(v,id);return openExtra(v,Page::Photo);}
          station(v,id);
        }
        break;
      }
      case Page::Settings: return updateSetting(v,now);
      case Page::MoreSettings: return moreSettings(v);
      case Page::Alerts: {
        int m=screen::settingRow(y);
        if(m==4) {v.soundOrigin=v.page;v.page=Page::AlertSound;return Repaint;}
        if(m>=4 || x<158 || (x>=234 && x<388)) break;
        int n=Options::maxLevel(m)+1;
        auto &level=v.options.levels[m];
        level=(level+n+(x<311?-1:1))%n;
        return Save;
      }
      case Page::Records:
        if(v.log && y>=67 && y<262) station(v,v.log->records[(y-67)/65].id);
        break;
      case Page::TouchTest: {
        int a=x-screen::targetX[v.target],b=y-screen::targetY[v.target];
        v.tx=x;v.ty=y;v.miss=int(sqrtf(a*a+b*b)+.5f);
        if(v.miss<=22) v.target=(v.target+1)%5;
        break;
      }
      case Page::ColorTest:v.color=(v.color+1)%6;break;
      case Page::Events:case Page::StormWatch:case Page::Cyclones: {
        int size=v.page==Page::Events?(v.log?v.log->count:0):v.page==Page::StormWatch?
                 v.area.watchCount:(v.stations?v.stations->cyclones.count:0);
        if(y>=230 || abs(dy)>40 || swipe) {
          int delta=abs(dy)>40?(dy<0?1:-1):swipe?step:x<240?-1:1;
          if(v.offset+4*delta>=0 && v.offset+4*delta<size) v.offset+=4*delta;
        } else if(y>=70) {
          int index=v.offset+(y-70)/40;
          if(index>=size) break;
          if(v.page==Page::Events) station(v,v.log->events[index].id);
          else if(v.page==Page::StormWatch) station(v,v.stations->rows[v.area.watch[index]].id);
          else {strcpy(v.stormId,v.stations->cyclones.rows[index].id);v.page=Page::StormDetail;}
        }
        break;
      }
      case Page::StormDetail: {
        auto c=v.storm();
        if(!c || y<146) break;
        auto near=v.stormStations(*c);
        int i=(y-146)/42;
        if(i<near.count) station(v,v.stations->rows[near.rows[i].index].id);
        break;
      }
      case Page::Station:
        if (y>=218) {
          if (x<120 && v.selected()) return openExtra(v,Page::Scene);
          if (x>=120 && x<240) return openExtra(v,Page::Trend);
          if (x>=240 && x<360 && v.selected()) {
            v.map=buoy::Map{}; v.map.lon=v.selected()->lon;
            v.map.lat=v.selected()->lat; v.map.changeZoom(3); v.page=Page::Map;
          }
          if (x>=360) return openExtra(v,Page::Photo);
        } else if(y>=177) {
          if(x<160) {
            if(!strcmp(v.id,v.options.pinned)) v.options.pinned[0]=0;
            else strcpy(v.options.pinned,v.id);
            v.menuMore=false;
            select(v,v.metric);
            return Save;
          }
          if(x<320) {v.tools.beginCompare();v.page=Page::Compare;}
          else v.page=Page::Compass;
        } else if (swipe || now-started<1200) back(v);
        break;
      case Page::Scene:
        if (v.parent==Page::Home && y>=220) stationFromScene(v);
        else back(v);
        break;
      case Page::Trend:
        if(swipe) v.graph=(v.graph+step+4)%4;
        else if(y>=222) v.graph=x/120;
        break;
      case Page::Photo:
        if(y>=232 && v.loaded() && v.extra->pixels && v.extra->width>480)
          v.photoX=x*(v.extra->width-480)/479;
        break;
      default: break;
    }
    return Repaint;
  }
  static void stationFromScene(View &v) {
    v.origin=Page::Home;
    v.page=Page::Station;
  }
};
