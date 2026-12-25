"""Check DashboardUI.h offline with a test_dashboard JSON fixture and Chrome."""

import argparse
import html
import json
import os
from pathlib import Path
import re
import subprocess
import tempfile


TEST = """
window.addEventListener('load', () => {
  const check = (ok, message) => { if (!ok) throw Error(message) };
  try {
    check(!lost && data.stations.length, 'Expected reporting stations');
    check(document.documentElement.scrollWidth <= innerWidth, 'Page overflow');
    check($('metrics').children.length === 6, 'Metric tabs');
    check($('daily').children.length === 5, 'Daily report');
    const first = $('value').textContent;
    for (let i = 0; i < 6; ++i) {
      $('metrics').children[i].click();
      const values = data.stations.map(row => row[keys[i]]).filter(Number.isFinite);
      const best = i === 2 || i === 4 ? Math.min(...values) : Math.max(...values);
      const expected = i === 5 && !(best > 0) ? '—' : value(best, keys[i]-4);
      check($('value').textContent === expected, 'Ranking ' + names[i]);
    }
    $('metrics').children[0].click();
    if (data.stations.length > 10) {
      $('next').click();
      check(page === 1, 'Next');
      $('prev').click();
      check(page === 0, 'Previous');
    }
    $('units').value = 'us';
    $('units').onchange();
    check(us && value(1, 0) === '3.3 ft' && value(0, 3) === '32.0 °F', 'Imperial');
    $('units').value = 'si';
    $('units').onchange();
    check(!us && value(1, 1) === '1.0 m/s', 'Metric');
    $('units').value = 'auto';
    $('units').onchange();
    check($('value').textContent === first, 'Display units');
    const search = $('search');
    search.value = data.stations[0][0].toLowerCase();
    search.oninput();
    check($('directory').textContent.includes(data.stations[0][0]), 'Search');
    search.value = 'nope!!';
    search.oninput();
    check($('directory').textContent.includes('No matching'), 'No results');
    search.value = '';
    search.oninput();
    const box = $('directory').firstElementChild;
    box.querySelector('summary').click();
    check(box.open, 'Details');
    box.open = false;
    const old = data;
    data = {...old, stations: [], cached: true};
    render();
    check($('status').textContent.includes('Saved snapshot') &&
          $('value').textContent === '—', 'Empty cache');
    data = old;
    lost = true;
    render();
    check($('status').textContent.includes('Disconnected'), 'Offline');
    lost = false;
    render();
    document.title = 'TEST_PASS';
  } catch (e) { document.title = 'FAIL ' + e.message }
});
"""


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("fixture", type=Path, help="Saved /data or test_dashboard JSON")
    parser.add_argument("--browser", default="chromium", help="Chrome or Chromium executable")
    parser.add_argument("--screenshot", type=Path, help="Optional desktop PNG")
    args = parser.parse_args()
    source = Path(__file__).resolve().parents[1] / "DashboardUI.h"
    page = source.read_text(encoding="utf-8").split('R"BUOY(')[1].split(')BUOY"')[0]
    data = json.loads(args.fixture.read_text(encoding="utf-8-sig"))
    fixture = json.dumps(data, allow_nan=False).replace("<", "\\u003c")
    stub = ("window.fetch=async url=>{if(url!=='/data')throw Error('Unexpected URL');"
            "return {ok:true,json:async()=>(" + fixture + ")}};")
    page = page.replace("<script>", "<script>" + stub).replace("</script>", TEST + "</script>")
    # Some headless browsers enforce a minimum window size. An iframe gives
    # the application the exact mobile viewport, even on those hosts.
    with tempfile.TemporaryDirectory() as tmp:
        test = Path(tmp) / "test.html"
        for width in (1120, 769, 390, 320):
            test.write_text(
                '<meta charset="utf-8"><style>body{margin:0}iframe{border:none}</style>'
                f'<iframe width="{width}" height="980" srcdoc="{html.escape(page)}"></iframe>'
                "<script>const el=document.querySelector('iframe');"
                "el.onload=()=>{document.title=el.contentDocument.title}</script>",
                encoding="utf-8",
            )
            cmd = [args.browser, "--headless", "--disable-background-networking",
                   "--disable-sync", "--no-first-run", "--no-default-browser-check",
                   "--disable-extensions", "--hide-scrollbars", "--user-data-dir=" + tmp,
                   f"--window-size={max(width, 540)},980", "--virtual-time-budget=1000",
                   "--dump-dom"]
            if args.screenshot and width == 1120:
                cmd.append("--screenshot=" + str(args.screenshot.resolve()))
            flags = subprocess.CREATE_NO_WINDOW if os.name == "nt" else 0
            result = subprocess.run(cmd + [test.as_uri()], capture_output=True, timeout=30,
                                    check=True, creationflags=flags)
            title = re.search(r"<title>(.*?)</title>", result.stdout.decode("utf-8", "replace"))
            if not title or title[1] != "TEST_PASS":
                raise RuntimeError(f"{width}px: {title[1] if title else 'No browser result'}")
            print(f"{width}px passed")


if __name__ == "__main__":
    main()
