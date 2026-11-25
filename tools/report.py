#!/usr/bin/env python3
"""Builds a self-contained HTML report from dlc_render stats (JSON) and traces (CSV).

    python3 tools/report.py qa/2026-10-31-music           # <track>-default traces: loudness and GR over time
    python3 tools/report.py qa/2026-10-31-modes --modes   # <track>-<mode> traces: each engine's GR per mode
"""
import csv
import glob
import json
import os
import sys

root = sys.argv[1]
by_mode = "--modes" in sys.argv[2:]
modes = [("parallel", "Parallel", "--m1"), ("series", "Series", "--m2"), ("fastled", "Fast-led", "--m3"), ("mix", "Mix", "--m4")]
names = {
    "thriller": "Michael Jackson - Thriller",
    "blankspace": "Taylor Swift - Blank Space",
    "kingkunta": "Kendrick Lamar - King Kunta",
    "miles": "Madlib - Miles",
    "ghettogospel": "2Pac - Ghetto Gospel (96 kHz)",
    "sleep": "The Roots - Sleep",
}

stats = []
for f in sorted(glob.glob(os.path.join(root, "stats", "*.json"))):
    d = json.load(open(f))
    d["tag"] = os.path.basename(f)[:-5]
    stats.append(d)

def load(key, tag):
    path = os.path.join(root, "traces", f"{key}-{tag}.csv")
    if not os.path.exists(path):
        return None
    rows = list(csv.DictReader(open(path)))
    out = {"t": [], "lin": [], "lout": [], "gs": [], "gf": []}
    for i in range(0, len(rows) - 9, 10):   # 100 ms points; fast GR keeps the worst of each
        chunk = rows[i:i + 10]
        out["t"].append(round(float(chunk[0]["t"]), 1))
        out["lin"].append(round(max(-60.0, float(chunk[0]["in_momentary"])), 2))
        out["lout"].append(round(max(-60.0, float(chunk[0]["out_momentary"])), 2))
        out["gs"].append(round(float(chunk[0]["slow_gr"]), 2))
        out["gf"].append(round(min(float(r["fast_gr"]) for r in chunk), 2))
    return out

# Each track gets a pair of charts: {title, unit, yMin, yMax (None = fit), series: [{name, color, dash, values}]}.
# Every track with a trace is charted; the known reference tracks keep their full names and order.
found = {os.path.basename(f)[:-4].rsplit("-", 1)[0] for f in glob.glob(os.path.join(root, "traces", "*-*.csv"))}
keys = [k for k in names if k in found] + sorted(found - set(names))
tracks = []
for key in keys:
    title = names.get(key, key)
    if by_mode:
        runs = [(label, color, load(key, tag)) for tag, label, color in modes]
        runs = [r for r in runs if r[2] is not None]
        if not runs:
            continue
        t = runs[0][2]["t"]
        charts = [
            {"title": "Slow engine gain reduction (dB)", "unit": "dB", "yMin": None, "yMax": 0,
             "series": [{"name": label, "color": color, "values": d["gs"]} for label, color, d in runs]},
            {"title": "Fast engine gain reduction (dB)", "unit": "dB", "yMin": None, "yMax": 0,
             "series": [{"name": label, "color": color, "values": d["gf"]} for label, color, d in runs]},
        ]
    else:
        d = load(key, "default")
        if d is None:
            continue
        t = d["t"]
        charts = [
            {"title": "Momentary loudness (LUFS)", "unit": "LUFS", "yMin": -40, "yMax": 0,
             "series": [{"name": "Original", "color": "--input", "dash": True, "values": d["lin"]},
                        {"name": "Processed", "color": "--output", "values": d["lout"]}]},
            {"title": "Gain reduction (dB)", "unit": "dB", "yMin": None, "yMax": 0,
             "series": [{"name": "Slow engine", "color": "--slow", "values": d["gs"]},
                        {"name": "Fast engine", "color": "--fast", "values": d["gf"]}]},
        ]
    tracks.append({"title": title, "t": t, "charts": charts})

def row(d):
    return (f"<tr><td>{d['tag']}</td><td>{d['in_integrated_lufs']:.1f} → {d['out_integrated_lufs']:.1f}</td>"
            f"<td>{d['in_lra_lu']:.1f} → {d['out_lra_lu']:.1f}</td><td>{d['in_crest95_db']:.1f} → {d['out_crest95_db']:.1f}</td>"
            f"<td>{d['slow_gr_mean_db']:.2f} / {d['slow_gr_max_db']:.1f}</td><td>{d['fast_gr_mean_db']:.2f} / {d['fast_gr_max_db']:.1f}</td>"
            f"<td>{d['fast_active_pct']:.1f}%</td><td>{d['realtime_factor']:.0f}×</td></tr>")

table = "\n".join(row(d) for d in stats)

html = """<!doctype html>
<html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>DualSone Test</title>
<style>
:root { color-scheme: light; --surface:#fcfcfb; --surface-2:#f3f2ef; --text:#0b0b0b; --text-2:#52514e; --muted:#8a8984;
  --grid:#e6e5e1; --input:#8a8984; --output:#6250d6; --slow:#2a78d6; --fast:#eb6834;
  --m1:#2a78d6; --m2:#eb6834; --m3:#1baf7a; --m4:#eda100; }
@media (prefers-color-scheme: dark) { :root:not([data-theme="light"]) { color-scheme: dark; --surface:#1a1a19; --surface-2:#242422;
  --text:#f0efec; --text-2:#c3c2b7; --muted:#8f8e86; --grid:#33332f; --input:#8f8e86; --output:#9085e9; --slow:#3987e5; --fast:#d95926;
  --m1:#3987e5; --m2:#d95926; --m3:#199e70; --m4:#c98500; } }
:root[data-theme="dark"] { color-scheme: dark; --surface:#1a1a19; --surface-2:#242422; --text:#f0efec; --text-2:#c3c2b7; --muted:#8f8e86;
  --grid:#33332f; --input:#8f8e86; --output:#9085e9; --slow:#3987e5; --fast:#d95926;
  --m1:#3987e5; --m2:#d95926; --m3:#199e70; --m4:#c98500; }
body { margin:0; background:var(--surface); color:var(--text); font:15px/1.5 -apple-system, system-ui, sans-serif; }
main { max-width:1100px; margin:0 auto; padding:24px 16px 64px; }
h1 { font-size:26px; margin:0 0 4px; } h2 { font-size:18px; margin:36px 0 8px; } h3 { font-size:15px; margin:20px 0 4px; }
p, li { color:var(--text-2); max-width:75ch; }
.tablewrap { overflow-x:auto; } table { border-collapse:collapse; font-size:13px; font-variant-numeric:tabular-nums; width:100%; }
th, td { text-align:right; padding:5px 10px; border-bottom:1px solid var(--grid); white-space:nowrap; }
th:first-child, td:first-child { text-align:left; } th { color:var(--text-2); font-weight:600; }
.pair { display:grid; grid-template-columns:1fr 1fr; gap:16px; } @media (max-width:760px) { .pair { grid-template-columns:1fr; } }
.chart { position:relative; background:var(--surface-2); border-radius:8px; padding:10px 10px 4px; }
.chart .title { font-size:13px; color:var(--text-2); margin:0 0 2px 4px; }
.legend { display:flex; gap:14px; font-size:12px; color:var(--text-2); margin:0 0 4px 4px; }
.legend span::before { content:""; display:inline-block; width:14px; height:0; vertical-align:middle; margin-right:6px; border-top:2px var(--d, solid) var(--c); }
svg { display:block; width:100%; height:200px; overflow:visible; }
.tip { position:absolute; pointer-events:none; background:var(--surface); color:var(--text); border:1px solid var(--grid);
  border-radius:6px; padding:6px 8px; font-size:12px; font-variant-numeric:tabular-nums; display:none; white-space:nowrap; z-index:2; }
code { font-size:13px; }
</style></head><body><main>
<h1>DualSone: """ + ("modes" if by_mode else "music test") + """</h1>
<p>Offline renders through the plugin's DSP core (the same code the VST3/AU runs), 512-sample blocks, latency compensated.
Default settings unless the render name says otherwise: Threshold −18 LUFS, K-weighted detector; slow engine 2:1, attack 800 ms,
release 2.5 s, 400 ms window; fast engine crest 6 dB, 3:1, attack 10 ms, release 100 ms, lookahead 100%.</p>

<h2>Summary</h2>
<div class="tablewrap"><table>
<thead><tr><th>Render</th><th>Integrated LUFS in → out</th><th>LRA (LU)</th><th>Crest95 (dB)</th><th>Slow GR mean / max</th>
<th>Fast GR mean / max</th><th>Fast active</th><th>Speed</th></tr></thead>
<tbody>
""" + table + """
</tbody></table></div>
<p><b>Crest95</b>: per 3 s window, the 95th percentile of the 5 ms loudness minus the short-term loudness (median over the song),
which is what the fast engine works on. <b>Fast active</b>: share of time the fast engine holds more than 1 dB of reduction.
Variants: <code>punch</code> = lookahead 0%, attack 20 ms, release 80 ms; <code>glue</code> = attack 30 ms, release 300 ms,
crest 4 dB, 2:1; <code>slowonly</code> / <code>fastonly</code> switch the other engine off. No makeup gain is applied.</p>

""" + ("""<h2>Each engine per mode</h2>
<p>Left: the slow engine's gain reduction in each mode. Right: the fast engine's; each point is the deepest value in its
100 ms. Parallel and Series share the fast engine, so their fast lines coincide. Hover for values.</p>""" if by_mode else """<h2>Over time (default settings)</h2>
<p>Left: momentary loudness (400 ms, BS.1770) of the original and the processed output. Right: each engine's gain reduction;
the fast line shows the deepest value in each 100 ms. Hover for values.</p>""") + """
<div id="tracks"></div>
</main>
<script>
const tracks = """ + json.dumps(tracks, separators=(",", ":")) + """;
const css = n => getComputedStyle(document.documentElement).getPropertyValue(n).trim();

function chart(host, spec, t) {
  const { title, series, unit } = spec;
  const yMax = spec.yMax;
  const yMin = spec.yMin !== null ? spec.yMin : Math.min(-8, Math.floor(Math.min(...series.flatMap(s => s.values)) / 2) * 2);
  const box = document.createElement("div"); box.className = "chart";
  box.innerHTML = `<div class="title">${title}</div><div class="legend">${series.map(s =>
    `<span style="--c:var(${s.color});--d:${s.dash ? "dashed" : "solid"}">${s.name}</span>`).join("")}</div>`;
  const svgNS = "http://www.w3.org/2000/svg";
  const svg = document.createElementNS(svgNS, "svg");
  const tip = document.createElement("div"); tip.className = "tip";
  box.append(svg, tip); host.append(box);

  function draw() {
    const W = svg.clientWidth || 500, H = 200, L = 36, R = 8, T = 6, B = 22;
    svg.setAttribute("viewBox", `0 0 ${W} ${H}`); svg.innerHTML = "";
    const x = v => L + (v - t[0]) / (t[t.length - 1] - t[0]) * (W - L - R);
    const y = v => T + (yMax - Math.max(yMin, Math.min(yMax, v))) / (yMax - yMin) * (H - T - B);
    const step = (yMax - yMin) / 4;
    for (let v = yMin; v <= yMax + 1e-9; v += step) {
      const ln = document.createElementNS(svgNS, "line");
      Object.entries({ x1: L, x2: W - R, y1: y(v), y2: y(v), stroke: css("--grid") }).forEach(([k, a]) => ln.setAttribute(k, a));
      svg.append(ln);
      const tx = document.createElementNS(svgNS, "text");
      Object.entries({ x: L - 6, y: y(v) + 4, "text-anchor": "end", "font-size": 11, fill: css("--muted") }).forEach(([k, a]) => tx.setAttribute(k, a));
      tx.textContent = Math.round(v); svg.append(tx);
    }
    const tEnd = t[t.length - 1], tStep = tEnd > 240 ? 60 : 30;
    for (let s = 0; s <= tEnd; s += tStep) {
      const tx = document.createElementNS(svgNS, "text");
      Object.entries({ x: x(s), y: H - 6, "text-anchor": "middle", "font-size": 11, fill: css("--muted") }).forEach(([k, a]) => tx.setAttribute(k, a));
      tx.textContent = `${Math.floor(s / 60)}:${String(s % 60).padStart(2, "0")}`; svg.append(tx);
    }
    for (const s of series) {
      const p = document.createElementNS(svgNS, "path");
      p.setAttribute("d", s.values.map((v, i) => `${i ? "L" : "M"}${x(t[i]).toFixed(1)},${y(v).toFixed(1)}`).join(""));
      Object.entries({ fill: "none", stroke: css(s.color), "stroke-width": 1.5, "stroke-linejoin": "round", "stroke-dasharray": s.dash ? "4 3" : "none" }).forEach(([k, a]) => p.setAttribute(k, a));
      svg.append(p);
    }
    const cross = document.createElementNS(svgNS, "line");
    Object.entries({ y1: T, y2: H - B, stroke: css("--text-2"), "stroke-width": 1, visibility: "hidden" }).forEach(([k, a]) => cross.setAttribute(k, a));
    svg.append(cross);
    svg.onpointermove = e => {
      const r = svg.getBoundingClientRect(), px = (e.clientX - r.left) * W / r.width;
      const tv = t[0] + (px - L) / (W - L - R) * (t[t.length - 1] - t[0]);
      const i = Math.max(0, Math.min(t.length - 1, Math.round((tv - t[0]) / (t[1] - t[0]))));
      cross.setAttribute("x1", x(t[i])); cross.setAttribute("x2", x(t[i])); cross.setAttribute("visibility", "visible");
      const m = Math.floor(t[i] / 60), sec = (t[i] % 60).toFixed(1).padStart(4, "0");
      tip.innerHTML = `<b>${m}:${sec}</b><br>` + series.map(s => `${s.name}: ${s.values[i] <= -60 ? "silence" : s.values[i].toFixed(1) + " " + unit}`).join("<br>");
      tip.style.display = "block";
      const left = (x(t[i]) / W) * r.width + 14;
      tip.style.left = (left + tip.offsetWidth > r.width ? left - tip.offsetWidth - 28 : left) + "px";
      tip.style.top = "36px";
    };
    svg.onpointerleave = () => { cross.setAttribute("visibility", "hidden"); tip.style.display = "none"; };
  }
  draw();
  new ResizeObserver(draw).observe(svg);
  matchMedia("(prefers-color-scheme: dark)").addEventListener("change", draw);
}

const host = document.getElementById("tracks");
for (const tr of tracks) {
  const h = document.createElement("h3"); h.textContent = tr.title; host.append(h);
  const pair = document.createElement("div"); pair.className = "pair"; host.append(pair);
  for (const spec of tr.charts) chart(pair, spec, tr.t);
}
</script></body></html>
"""
out = os.path.join(root, "report.html")
open(out, "w").write(html)
print(out)
