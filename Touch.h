#pragma once
#include "Screen.h"

// No hardware effects here. Simulated and physical reports take the same path.
struct Touch {
  using View = screen::View;
  using Page = screen::Page;
  using SettingsTab = screen::SettingsTab;
  enum Result { None, Repaint, Setup, Cancel, Save, Load };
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
      case Page::Settings: case Page::Station: v.page=v.origin; break;
      case Page::Trend: case Page::Scene: case Page::Photo: v.page=v.parent; break;
      case Page::Menu: v.page=Page::Home; break;
      default: v.page=Page::Menu; break;
    }
    if ((v.page==Page::Saved || v.page==Page::Top || v.page==Page::Cams) &&
        v.offset>=v.listSize()) v.offset=0;
  }
  static Result saveStation(View &v) {
    if (v.options.toggle(v.id)) return Save;
    return Repaint;
  }
  static Result openSettings(View &v) {
    v.origin=v.page;
    v.settingsTab=SettingsTab::General;
    v.page=Page::Settings;
    return Repaint;
  }
  static Result choose(uint8_t &setting,int value) {
    if (setting==value) return Repaint;
    setting=value;
    return Save;
  }
  Result updateSetting(View &v) const {
    const int row=screen::settingRow(y);
    if (row==4) {
      v.settingsTab=static_cast<SettingsTab>(x/(screen::width/3));
      return Repaint;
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
  Result update(const uint8_t *report,uint32_t now,View &v,bool inSetup) {
    if (!(report[0]&0x80)) return None;
    const int points=report[0]&15;
    // One action per contact. In particular, releasing Cancel must not also
    // select the dashboard tab underneath it or reopen a network dialog.
    if (consumed) {
      if (!points) consumed=down=false;
      return None;
    }
    if (points==1) {
      int px=report[2]+report[3]*256,py=report[4]+report[5]*256;
      if (px>=480 || py>=272) {down=false; consumed=true; return None;}
      if (!down) {
        x=x0=px; y=y0=py; started=now; down=true;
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
          (v.page==Page::Station && y>=218) ||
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
      if (setupContact || inSetup || y0<40 || y0>=232) return None;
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
    if (v.page==Page::Home) {
      const auto &winner=v.feed.data.best[v.metric];
      if (swipe) select(v,v.metric+step);
      else if (y>=screen::seaBottom) select(v,x/80);
      else if (y<40) {
        if(x>=screen::gearLeft) return openSettings(v);
        if(x>=370) {v.options.automatic=!v.options.automatic;return Save;}
        v.page=Page::Menu;
      } else if (!v.online && !v.feed.data.reporting && y>=65 && y<screen::seaTop &&
                 x>=80 && x<400) return Setup;
      else if (winner.id[0]) {
        if(y>=screen::seaTop) {point(v,winner.id);return openExtra(v,Page::Scene);}
        if(x>=247) {point(v,winner.id);v.page=Page::Map;v.map=buoy::Map{};}
        else station(v,winner.id);
      }
      return Repaint;
    }
    if (y0<40 && y<40) {
      if(x<94) back(v);
      else if(x>=370) {
        if(v.page==Page::Station) return saveStation(v);
        if(v.page==Page::Trend || v.page==Page::Photo) return Load;
        if(v.page==Page::Map) v.map=buoy::Map{};
        if(v.page==Page::Top) {v.metric=(v.metric+1)%buoy::Count;v.offset=0;}
        if(v.page==Page::Menu) v.page=Page::Home;
      }
      return Repaint;
    }
    if (y<40) return None;
    switch(v.page) {
      case Page::Menu: {
        constexpr Page pages[]={Page::Map,Page::Top,Page::Saved,Page::Cams,Page::Settings,Page::Home};
        const Page target=pages[((y-40)*3/232)*2+x/240];
        if (target==Page::Settings) return openSettings(v);
        v.page=target;
        v.offset=0;
        if (v.page==Page::Map) {v.map=buoy::Map{}; v.id[0]=0;}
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
          int hit=v.map.nearest(*v.stations,x,y,r ? int(r-v.stations->rows) : -1);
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
      case Page::Settings: return updateSetting(v);
      case Page::Station:
        if (y>=218) {
          if (x<120 && v.selected()) return openExtra(v,Page::Scene);
          if (x>=120 && x<240) return openExtra(v,Page::Trend);
          if (x>=240 && x<360 && v.selected()) {
            v.map=buoy::Map{}; v.map.lon=v.selected()->lon;
            v.map.lat=v.selected()->lat; v.map.changeZoom(3); v.page=Page::Map;
          }
          if (x>=360) return openExtra(v,Page::Photo);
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
