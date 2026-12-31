"""Render a self-contained link-health report from the host lab CSV."""
import argparse
import csv
import html
import json
from collections import Counter
from pathlib import Path

COLUMNS = ("time_ms", "scenario", "event", "status", "boot", "seq", "adc",
           "accepted", "missing", "duplicates", "stale", "invalid", "resets")
COUNTERS = COLUMNS[7:]
COLORS = {"waiting": "#94a3b8", "healthy": "#20866d",
          "degraded": "#d49a31", "offline": "#b74f4f"}
EVENTS = {"tick", "no_frame", "accepted", "gap", "new_boot", "duplicate",
          "stale", "bad_frame"}

def load_trace(path):
    """Reject malformed or nonmonotonic traces instead of plotting false data."""
    rows = []
    with Path(path).open(newline="", encoding="utf-8") as stream:
        reader = csv.DictReader(stream)
        if reader.fieldnames != list(COLUMNS):
            raise ValueError("unexpected trace columns")
        for n, raw in enumerate(reader, 2):
            try:
                if None in raw or any(v is None for v in raw.values()):
                    raise ValueError("wrong number of fields")
                row = dict(raw)
                for key in ("time_ms", *COUNTERS):
                    row[key] = int(raw[key])
                    if row[key] < 0:
                        raise ValueError("negative time or counter")
                for key, limit in (("boot", 65535), ("seq", 65535), ("adc", 4095)):
                    row[key] = None if raw[key] == "" else int(raw[key])
                    if row[key] is not None and not 0 <= row[key] <= limit:
                        raise ValueError("sample field out of range")
                if not row["scenario"] or row["event"] not in EVENTS or row["status"] not in COLORS:
                    raise ValueError("unknown status, event, or empty scenario")
                sample_fields = [row[k] for k in ("boot", "seq", "adc")]
                if (row["accepted"] == 0 and any(v is not None for v in sample_fields)
                    or row["accepted"] > 0 and any(v is None for v in sample_fields)):
                    raise ValueError("sample fields disagree with accepted count")
                if rows and (row["time_ms"] < rows[-1]["time_ms"] or
                             any(row[k] < rows[-1][k] for k in COUNTERS)):
                    raise ValueError("time or counter moved backward")
            except (ValueError, TypeError) as exc:
                raise ValueError(f"line {n}: {exc}") from exc
            rows.append(row)
    if not rows:
        raise ValueError("empty trace")
    return rows

def summarize(rows):
    last = rows[-1]
    return {"observations": len(rows), "duration_ms": last["time_ms"] - rows[0]["time_ms"],
            "final_status": last["status"], **{k: last[k] for k in COUNTERS},
            "status_observations": dict(Counter(row["status"] for row in rows)),
            "events": dict(Counter(row["event"] for row in rows))}

def timeline(rows):
    """Plot observed states at logged instants; not an interpolated uptime metric."""
    count = len(rows)
    width, height = max(980, 80 + count * 52), 300
    pitch = (width - 100) / count
    parts = [f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {width} {height}" role="img" aria-labelledby="title desc">',
             '<title id="title">UART link health during the fault-injection demo</title>',
             '<desc id="desc">Colored observations of waiting, healthy, degraded and offline at logged times. Columns are equally spaced observations, not duration.</desc>',
             '<rect width="100%" height="100%" rx="14" fill="#f6f8fa"/>',
             '<g font-family="Arial,sans-serif" fill="#172b38">',
             '<text x="30" y="38" font-size="23" font-weight="bold">SerialBench · fault-injection trace</text>',
             '<text x="30" y="63" font-size="13">Synthetic host simulation • each column is a logged observation (not elapsed width)</text>']
    for i, (label, color) in enumerate(COLORS.items()):
        x = 30 + i * 140
        parts += [f'<rect x="{x}" y="83" width="15" height="15" rx="3" fill="{color}"/>',
                  f'<text x="{x+22}" y="95" font-size="13">{label}</text>']
    for n, row in enumerate(rows):
        x = 55 + n * pitch
        color = COLORS[row["status"]]
        event = html.escape(row["scenario"].replace("_", " "))
        # Keep long scenarios in tooltip and show only seconds plus event codes.
        seconds = f'{row["time_ms"]/1000:g}s'
        parts += [f'<rect x="{x:.1f}" y="123" width="{pitch-7:.1f}" height="60" rx="5" fill="{color}"><title>{seconds}: {event} ({row["status"]})</title></rect>',
                  f'<text x="{x+(pitch-7)/2:.1f}" y="203" text-anchor="middle" font-size="12">{seconds}</text>']
        label = {"duplicate":"D", "stale":"S", "bad_frame":"B", "gap":"G", "new_boot":"R"}.get(row["event"], "")
        if label:
            parts.append(f'<text x="{x+(pitch-7)/2:.1f}" y="160" text-anchor="middle" font-weight="bold" font-size="16" fill="#fff">{label}</text>')
    parts += ['<text x="30" y="239" font-size="13">D duplicate · S stale · B invalid frame · G sequence gap · R sender reboot</text>',
              '<text x="30" y="266" font-size="13" fill="#496174">Green returns after two consecutive valid samples; red marks timeout.</text>',
              '</g></svg>']
    return "".join(parts)

def create_report(rows, outdir):
    outdir = Path(outdir)
    outdir.mkdir(parents=True, exist_ok=True)
    summary = summarize(rows)
    svg = timeline(rows)
    (outdir / "timeline.svg").write_text(svg, encoding="utf-8")
    (outdir / "summary.json").write_text(json.dumps(summary, indent=2) + "\n", encoding="utf-8")
    heading = ("time_ms", "scenario", "event", "status", "boot", "seq", "adc", *COUNTERS)
    table_rows = []
    for row in rows:
        cells = "".join(f"<td>{html.escape(str(row[k])) if row[k] is not None else '—'}</td>" for k in heading)
        table_rows.append(f'<tr>{cells}</tr>')
    stats = "".join(f'<div><strong>{summary[key]}</strong><small>{key}</small></div>' for key in COUNTERS)
    page = f"""<!doctype html><html lang="en"><meta charset="utf-8">
<title>SerialBench | Link health report</title><style>
body{{font:16px system-ui,sans-serif;background:#f8fafb;color:#182b38;margin:30px auto;max-width:1100px;padding:0 15px}}
h1{{font-size:28px}} .stats{{display:grid;grid-template-columns:repeat(auto-fit,minmax(120px,1fr));gap:12px;margin:22px 0}}
.stats div{{background:white;padding:14px;border:1px solid #dce5e8;border-radius:8px}} strong,small{{display:block}} strong{{font-size:26px}} small{{color:#536974}}
svg{{width:100%;height:auto}} .scroll{{overflow-x:auto}} table{{border-collapse:collapse;width:100%;background:white;font-size:13px}}
td,th{{padding:9px;border-bottom:1px solid #dce5e8;text-align:left}} th{{background:#204354;color:white;white-space:nowrap}} tr:nth-child(even){{background:#eff4f5}}
</style><main><h1>SerialBench: UART sensor link</h1><p>Deterministic synthetic host simulation; no physical-board measurement.</p>
<p>{summary['observations']} logged observations over {summary['duration_ms']/1000:g} seconds. Final state: <b>{summary['final_status']}</b>.</p>
<div class="stats">{stats}</div>{svg}<h2>Event trace</h2><p>ADC values are the last accepted sample, not an updated reading during a stale or offline event. Counts are cumulative; missing counts inferred sequence gaps.</p>
<div class="scroll"><table><thead><tr>{''.join(f'<th>{k}</th>' for k in heading)}</tr></thead><tbody>{''.join(table_rows)}</tbody></table></div></main></html>"""
    (outdir / "report.html").write_text(page, encoding="utf-8")
    return summary

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("trace", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    try:
        summary = create_report(load_trace(args.trace), args.output)
    except (OSError, ValueError) as exc:
        parser.exit(1, f"report: {exc}\n")
    print(json.dumps(summary, indent=2))

if __name__ == "__main__":
    main()
