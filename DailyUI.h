#pragma once
// Included alongside WatchUI.h so the report shares the clock and unit settings.
void dailyReport(const View &v) {
  header("Daily ocean report");
  if (!v.daily) {
    banner(126,"Report unavailable","Not enough memory to collect readings");
    return;
  }
  const auto &s=v.daily->report;
  if (!s.rows[0].id[0] && !s.rows[1].id[0] && !s.rows[2].id[0]) {
    banner(118,"Waiting for live observations","Worldwide   /   Last 24 hours");
    center(240,178,small,"Collection starts with the first live download.",muted);
    return;
  }
  char line[100],when[56],value[32];
  const unsigned mins=(s.last-s.first)/60;
  char elapsed[24];
  age(elapsed,v.utc,s.last);
  if (s.updates==1)
    snprintf(line,sizeof line,"Worldwide, last 24h   /   1 update   /   %s ago",elapsed);
  else
    snprintf(line,sizeof line,"Worldwide, last 24h   /   %d updates over %uh %02um   /   %s ago",
             s.updates,mins/60,mins%60,elapsed);
  center(240,60,small,line,muted);
  const char *labels[]={"Highest waves","Strongest wind","Lowest pressure",
                        "Fastest wave rise","Fastest pressure drop"};
  for (int i=0;i<5;++i) {
    const auto &e=s.rows[i];
    int y=70+40*i;
    if (!(i%2)) rect(0,y,480,40,blue);
    text(14,y+16,small,labels[i],ink);
    if (!e.id[0]) {
      text(14,y+33,small,i<3?"No measurement":"No qualifying change yet",muted);
      continue;
    }
    if (s.recordMask&(1U<<i)) text(163,y+16,small,"NEW RECORD",gold);
    dated(when,e.time,v.options);
    text(14,y+33,small,e.id,mint);
    text(115,y+33,small,when,muted,303);
    if (i==4) {
      const float rate=v.options.displayValue(e.value,Pressure);
      snprintf(value,sizeof value,v.options.units?"%.2f inHg/h":"%.1f hPa/h",rate);
    } else valueStr(value,e.value,e.metric,v.options);
    const Glyph *font=measure(body,value)>141?small:body;
    text(446-measure(font,value),y+26,font,value,accent[e.metric]);
    text(458,y+25,small,">",mint);
  }
}
