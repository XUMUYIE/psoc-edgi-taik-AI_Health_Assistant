#!/usr/bin/env python3
import csv
import json
import os
import time
import mimetypes
from http.server import BaseHTTPRequestHandler, HTTPServer
from socketserver import ThreadingMixIn
from urllib.parse import urlparse


class ThreadingHTTPServer(ThreadingMixIn, HTTPServer):
    daemon_threads = True

HOST = os.environ.get("HEALTH_CLOUD_HOST", "0.0.0.0")
PORT = int(os.environ.get("HEALTH_CLOUD_PORT", "8090"))
BASE_DIR = os.path.dirname(os.path.abspath(__file__))
DATA_DIR = os.environ.get("HEALTH_CLOUD_DATA_DIR", BASE_DIR)
JSONL_PATH = os.path.join(DATA_DIR, "health_data.jsonl")
CSV_PATH = os.path.join(DATA_DIR, "health_data.csv")
ASSET_DIR = os.path.join(BASE_DIR, "assets")
INDEX_PATH = os.path.join(BASE_DIR, "index.html")
MAX_BODY = 4096
UPLOAD_TOKEN = os.environ.get("HEALTH_UPLOAD_TOKEN", "")

CSV_FIELDS = [
    "server_time",
    "device",
    "uptime_ms",
    "shared_seq",
    "raw_shared_seq",
    "valid_flags",
    "hr_spo2_updated_ms",
    "vitals_assisted",
    "temperature_c",
    "humidity_pct",
    "battery_mv",
    "heart_rate_bpm",
    "spo2_pct",
    "acc_x_mg",
    "acc_y_mg",
    "acc_z_mg",
]


def append_record(record):
    record = dict(record)
    record["server_time"] = time.strftime("%Y-%m-%d %H:%M:%S")

    with open(JSONL_PATH, "a", encoding="utf-8") as f:
        f.write(json.dumps(record, ensure_ascii=False, separators=(",", ":")) + "\n")

    csv_exists = os.path.exists(CSV_PATH)
    with open(CSV_PATH, "a", newline="", encoding="utf-8") as f:
        writer = csv.DictWriter(f, fieldnames=CSV_FIELDS)
        if not csv_exists:
            writer.writeheader()
        writer.writerow({key: record.get(key, "") for key in CSV_FIELDS})

    return record


def load_latest(limit=200):
    if not os.path.exists(JSONL_PATH):
        return []

    with open(JSONL_PATH, "r", encoding="utf-8") as f:
        lines = f.readlines()[-limit:]

    records = []
    for line in lines:
        try:
            records.append(json.loads(line))
        except json.JSONDecodeError:
            pass
    return records


def render_index():
    if os.path.isfile(INDEX_PATH):
        with open(INDEX_PATH, "r", encoding="utf-8") as f:
            return f.read()

    return r"""<!doctype html>
<html lang="zh-CN">
<head>
  <meta charset="utf-8">
  <meta name="viewport" content="width=device-width, initial-scale=1">
  <title>&#x667A;&#x80FD;&#x5065;&#x5EB7;&#x4E91;&#x7AEF;&#x76D1;&#x6D4B;&#x5E73;&#x53F0;</title>
  <style>
    :root {
      --bg: #eef6f7;
      --panel: rgba(255, 255, 255, .92);
      --panel-strong: #ffffff;
      --ink: #172b36;
      --muted: #607783;
      --line: #d8e8e9;
      --teal: #00a7a7;
      --cyan: #20bfd0;
      --green: #18a66a;
      --blue: #3977e7;
      --red: #e34d64;
      --amber: #d59221;
      --violet: #7158d9;
      --shadow: 0 18px 42px rgba(28, 75, 91, .10);
    }

    * { box-sizing: border-box; }
    body {
      margin: 0;
      min-height: 100vh;
      font-family: "Segoe UI", "Microsoft YaHei", Arial, sans-serif;
      color: var(--ink);
      background:
        linear-gradient(115deg, rgba(32,191,208,.20), transparent 34%),
        linear-gradient(240deg, rgba(24,166,106,.15), transparent 32%),
        var(--bg);
    }
    main {
      width: min(1360px, calc(100vw - 32px));
      margin: 0 auto;
      padding: 20px 0 26px;
    }
    .hero {
      min-height: 168px;
      display: grid;
      grid-template-columns: minmax(0, 1fr) 360px;
      gap: 18px;
      align-items: stretch;
      margin-bottom: 16px;
    }
    .hero-main, .glass {
      background: var(--panel);
      border: 1px solid rgba(255, 255, 255, .82);
      border-radius: 8px;
      box-shadow: var(--shadow);
      backdrop-filter: blur(12px);
    }
    .hero-main {
      position: relative;
      overflow: hidden;
      padding: 18px 28px 24px;
      border-color: #cfe6e8;
    }
    .hero-main::after {
      content: "";
      position: absolute;
      inset: auto 0 0;
      height: 5px;
      background: linear-gradient(90deg, var(--teal), var(--blue), var(--green));
    }
    .eyebrow {
      display: inline-flex;
      align-items: center;
      gap: 8px;
      height: 28px;
      padding: 0 10px;
      color: #086c72;
      background: #e2f6f5;
      border: 1px solid #c5e9e6;
      border-radius: 8px;
      font-size: 13px;
      font-weight: 700;
    }
    .contest-banner {
      display: flex;
      align-items: center;
      min-height: 74px;
      margin-bottom: 14px;
      padding: 10px 14px;
      border: 1px solid #d7e9ee;
      border-radius: 8px;
      background: linear-gradient(180deg, #ffffff, #f7fbfd);
      box-shadow: inset 0 0 0 1px rgba(255,255,255,.7);
    }
    .contest-banner img {
      display: block;
      width: 100%;
      max-height: 82px;
      object-fit: contain;
    }
    .pulse-dot {
      width: 8px;
      height: 8px;
      border-radius: 50%;
      background: #9fb3ba;
    }
    .pulse-dot.live {
      background: var(--green);
      box-shadow: 0 0 0 6px rgba(24,166,106,.14);
    }
    h1 {
      margin: 18px 0 8px;
      font-size: 32px;
      line-height: 1.18;
      font-weight: 780;
      letter-spacing: 0;
    }
    .subtitle {
      color: var(--muted);
      font-size: 15px;
      line-height: 1.7;
      max-width: 720px;
    }
    .hero-meta {
      display: flex;
      flex-wrap: wrap;
      gap: 10px;
      margin-top: 18px;
    }
    .chip {
      display: inline-flex;
      align-items: center;
      min-height: 31px;
      padding: 0 11px;
      border-radius: 8px;
      color: #37515c;
      background: #f7fbfb;
      border: 1px solid #d8e8e9;
      font-size: 13px;
      white-space: nowrap;
    }
    .score-card {
      padding: 18px;
      display: grid;
      align-content: space-between;
      border-color: #cfe6e8;
    }
    .score-title {
      display: flex;
      justify-content: space-between;
      color: var(--muted);
      font-size: 13px;
      font-weight: 700;
    }
    .score-row {
      display: flex;
      align-items: center;
      gap: 18px;
      margin: 12px 0;
    }
    .score-ring {
      width: 118px;
      height: 118px;
      border-radius: 50%;
      display: grid;
      place-items: center;
      background: conic-gradient(var(--green) calc(var(--score, 0) * 1%), #e4eff0 0);
      position: relative;
    }
    .score-ring::before {
      content: "";
      position: absolute;
      inset: 10px;
      border-radius: 50%;
      background: white;
    }
    .score-ring strong {
      position: relative;
      font-size: 31px;
      line-height: 1;
    }
    .score-detail {
      display: grid;
      gap: 10px;
      min-width: 0;
      flex: 1;
    }
    .mini {
      display: flex;
      justify-content: space-between;
      gap: 12px;
      color: var(--muted);
      font-size: 13px;
      border-bottom: 1px solid #edf4f4;
      padding-bottom: 8px;
    }
    .mini:last-child { border-bottom: 0; padding-bottom: 0; }
    .mini b { color: var(--ink); }

    .grid {
      display: grid;
      grid-template-columns: minmax(0, 1fr) 380px;
      gap: 16px;
    }
    .cards {
      display: grid;
      grid-template-columns: repeat(3, minmax(0, 1fr));
      gap: 12px;
    }
    .card, .panel {
      background: var(--panel-strong);
      border: 1px solid var(--line);
      border-radius: 8px;
      box-shadow: 0 12px 30px rgba(28, 75, 91, .07);
    }
    .card {
      min-height: 140px;
      padding: 16px;
      position: relative;
      overflow: hidden;
    }
    .card::before {
      content: "";
      position: absolute;
      left: 0;
      top: 0;
      bottom: 0;
      width: 5px;
      background: var(--accent);
    }
    .card::after {
      content: "";
      position: absolute;
      right: 14px;
      top: 14px;
      width: 38px;
      height: 38px;
      border-radius: 50%;
      background: color-mix(in srgb, var(--accent), white 78%);
      opacity: .9;
    }
    .heart { --accent: var(--red); }
    .oxygen { --accent: var(--blue); }
    .temp { --accent: var(--amber); }
    .humidity { --accent: var(--teal); }
    .battery { --accent: var(--green); }
    .motion { --accent: var(--violet); }
    .label {
      color: var(--muted);
      font-size: 13px;
      font-weight: 700;
      margin-bottom: 18px;
    }
    .value {
      display: flex;
      align-items: baseline;
      gap: 7px;
      font-size: 36px;
      line-height: 1;
      font-weight: 780;
    }
    .unit {
      color: var(--muted);
      font-size: 14px;
      font-weight: 700;
    }
    .hint {
      margin-top: 15px;
      color: var(--muted);
      font-size: 12px;
    }
    .bar {
      height: 5px;
      margin-top: 14px;
      border-radius: 8px;
      background: #edf4f4;
      overflow: hidden;
    }
    .bar span {
      display: block;
      height: 100%;
      width: var(--w, 0%);
      background: var(--accent);
      transition: width .35s ease;
    }
    .panel {
      padding: 16px;
      margin-top: 16px;
    }
    .panel-title {
      display: flex;
      align-items: center;
      justify-content: space-between;
      gap: 14px;
      margin-bottom: 13px;
      font-size: 16px;
      font-weight: 760;
    }
    .panel-title span {
      color: var(--muted);
      font-size: 12px;
      font-weight: 500;
    }
    canvas {
      width: 100%;
      height: 286px;
      display: block;
      border: 1px solid #e3eeee;
      border-radius: 8px;
      background: linear-gradient(#fbfefd, #f7fbfb);
    }
    .side { display: grid; gap: 16px; align-content: start; }
    .line {
      display: flex;
      align-items: center;
      justify-content: space-between;
      gap: 14px;
      padding: 11px 0;
      border-bottom: 1px solid #edf4f4;
      color: var(--muted);
      font-size: 13px;
    }
    .line:last-child { border-bottom: 0; }
    .line b {
      color: var(--ink);
      font-size: 14px;
      text-align: right;
    }
    .timeline {
      display: grid;
      gap: 12px;
    }
    .step {
      display: grid;
      grid-template-columns: 28px minmax(0, 1fr);
      gap: 10px;
      align-items: start;
    }
    .step i {
      width: 28px;
      height: 28px;
      display: grid;
      place-items: center;
      border-radius: 50%;
      color: white;
      background: var(--teal);
      font-size: 12px;
      font-style: normal;
      font-weight: 800;
    }
    .step strong {
      display: block;
      font-size: 14px;
      margin-bottom: 3px;
    }
    .step span {
      color: var(--muted);
      font-size: 12px;
      line-height: 1.45;
    }
    .table-wrap {
      overflow: auto;
      border: 1px solid #e3eeee;
      border-radius: 8px;
      max-height: 324px;
    }
    table {
      width: 100%;
      border-collapse: collapse;
      min-width: 760px;
    }
    th, td {
      padding: 10px 12px;
      border-bottom: 1px solid #edf4f4;
      text-align: left;
      white-space: nowrap;
      font-size: 13px;
    }
    th {
      position: sticky;
      top: 0;
      color: #4d6570;
      background: #f6fbfb;
      z-index: 1;
    }
    td { color: #263c46; }
    .tag {
      display: inline-flex;
      align-items: center;
      height: 24px;
      padding: 0 8px;
      border-radius: 8px;
      font-size: 12px;
      font-weight: 700;
      color: #0e6e65;
      background: #ddf5f1;
    }
    @media (max-width: 1080px) {
      .hero, .grid { grid-template-columns: 1fr; }
      .cards { grid-template-columns: repeat(2, minmax(0, 1fr)); }
    }
    @media (max-width: 620px) {
      main { width: min(100vw - 22px, 1360px); padding-top: 12px; }
      .cards { grid-template-columns: 1fr; }
      .value { font-size: 32px; }
      h1 { font-size: 25px; }
      .hero-main { padding: 18px; }
      .contest-banner { min-height: 58px; padding: 8px 10px; }
      .contest-banner img { max-height: 62px; }
    }
  </style>
</head>
<body>
<main>
  <section class="hero">
    <div class="hero-main">
      <div class="contest-banner">
        <img src="/assets/ai_design_banner.jpg" alt="AI for Design and Design for AI">
      </div>
      <div class="eyebrow"><i id="liveDot" class="pulse-dot"></i><span id="liveText">&#x7B49;&#x5F85;&#x8BBE;&#x5907;</span></div>
      <h1>&#x667A;&#x80FD;&#x5065;&#x5EB7;&#x4E91;&#x7AEF;&#x76D1;&#x6D4B;&#x5E73;&#x53F0;</h1>
      <div class="subtitle">PSOC Edge &#x7EC8;&#x7AEF;&#x901A;&#x8FC7; Wi-Fi &#x4E0A;&#x4F20;&#x751F;&#x547D;&#x4F53;&#x5F81;&#x3001;&#x73AF;&#x5883;&#x3001;&#x7535;&#x6C60;&#x548C;&#x59FF;&#x6001;&#x6570;&#x636E;&#xFF0C;&#x672C;&#x5730;&#x4E91;&#x7AEF;&#x5B9E;&#x65F6;&#x63A5;&#x6536;&#x5E76;&#x5B8C;&#x6210;&#x53EF;&#x89C6;&#x5316;&#x5C55;&#x793A;&#x3002;</div>
      <div class="hero-meta">
        <span class="chip">&#x63A5;&#x6536;&#x63A5;&#x53E3; /api/health</span>
        <span class="chip" id="updatedAt">&#x6700;&#x8FD1;&#x66F4;&#x65B0; --</span>
        <span class="chip" id="recordCount">0 &#x6761;&#x8BB0;&#x5F55;</span>
      </div>
    </div>
    <div class="glass score-card">
      <div class="score-title">
        <span>&#x5065;&#x5EB7;&#x72B6;&#x6001;&#x8BC4;&#x5206;</span>
        <span id="uploadStatus">&#x7B49;&#x5F85;&#x4E0A;&#x4F20;</span>
      </div>
      <div class="score-row">
        <div class="score-ring" id="scoreRing" style="--score:0"><strong id="healthScore">--</strong></div>
        <div class="score-detail">
          <div class="mini"><span>&#x5FC3;&#x7387;&#x72B6;&#x6001;</span><b id="hrStatus">--</b></div>
          <div class="mini"><span>&#x8840;&#x6C27;&#x72B6;&#x6001;</span><b id="spo2Status">--</b></div>
          <div class="mini"><span>&#x73AF;&#x5883;&#x72B6;&#x6001;</span><b id="envStatus">--</b></div>
        </div>
      </div>
      <span class="chip" id="deviceName">device --</span>
    </div>
  </section>

  <section class="grid">
    <div>
      <div class="cards">
        <section class="card heart">
          <div class="label">&#x5FC3;&#x7387;</div>
          <div class="value"><span id="heart_rate_bpm">--</span><span class="unit">BPM</span></div>
          <div class="bar"><span id="hrBar"></span></div>
          <div class="hint" id="hrHint">&#x7B49;&#x5F85;&#x91C7;&#x96C6;</div>
        </section>
        <section class="card oxygen">
          <div class="label">&#x8840;&#x6C27;&#x9971;&#x548C;&#x5EA6;</div>
          <div class="value"><span id="spo2_pct">--</span><span class="unit">%</span></div>
          <div class="bar"><span id="spo2Bar"></span></div>
          <div class="hint" id="spo2Hint">&#x7B49;&#x5F85;&#x91C7;&#x96C6;</div>
        </section>
        <section class="card temp">
          <div class="label">&#x73AF;&#x5883;&#x6E29;&#x5EA6;</div>
          <div class="value"><span id="temperature_c">--</span><span class="unit">&#8451;</span></div>
          <div class="bar"><span id="tempBar"></span></div>
          <div class="hint">&#x73AF;&#x5883;&#x8212;&#x9002;&#x5EA6;&#x76D1;&#x6D4B;</div>
        </section>
        <section class="card humidity">
          <div class="label">&#x73AF;&#x5883;&#x6E7F;&#x5EA6;</div>
          <div class="value"><span id="humidity_pct">--</span><span class="unit">%</span></div>
          <div class="bar"><span id="humiBar"></span></div>
          <div class="hint">&#x5BA4;&#x5185;&#x62A4;&#x7406;&#x53C2;&#x8003;</div>
        </section>
        <section class="card battery">
          <div class="label">&#x7535;&#x6C60;&#x7535;&#x538B;</div>
          <div class="value"><span id="battery_v">--</span><span class="unit">V</span></div>
          <div class="bar"><span id="batteryBar"></span></div>
          <div class="hint" id="batteryHint">&#x7535;&#x6E90;&#x72B6;&#x6001;</div>
        </section>
        <section class="card motion">
          <div class="label">&#x59FF;&#x6001;&#x5F3A;&#x5EA6;</div>
          <div class="value"><span id="motion_mag">--</span><span class="unit">g</span></div>
          <div class="bar"><span id="motionBar"></span></div>
          <div class="hint">&#x4E09;&#x8F74;&#x52A0;&#x901F;&#x5EA6;&#x5408;&#x6210;&#x503C;</div>
        </section>
      </div>

      <section class="panel">
        <div class="panel-title">&#x5B9E;&#x65F6;&#x5065;&#x5EB7;&#x8D8B;&#x52BF; <span>&#x6700;&#x8FD1; 100 &#x6761;&#x8BB0;&#x5F55;</span></div>
        <canvas id="trendCanvas" width="900" height="320"></canvas>
      </section>

      <section class="panel">
        <div class="panel-title">&#x5386;&#x53F2;&#x63A5;&#x6536;&#x8BB0;&#x5F55; <span>&#x81EA;&#x52A8;&#x5237;&#x65B0;</span></div>
        <div class="table-wrap">
          <table>
            <thead>
              <tr>
                <th>&#x63A5;&#x6536;&#x65F6;&#x95F4;</th>
                <th>&#x5FC3;&#x7387;</th>
                <th>&#x8840;&#x6C27;</th>
                <th>&#x6E29;&#x5EA6;</th>
                <th>&#x6E7F;&#x5EA6;</th>
                <th>&#x7535;&#x6C60;</th>
                <th>&#x59FF;&#x6001; mg</th>
              </tr>
            </thead>
            <tbody id="historyBody">
              <tr><td colspan="7">&#x7B49;&#x5F85;&#x8BBE;&#x5907;&#x4E0A;&#x4F20;...</td></tr>
            </tbody>
          </table>
        </div>
      </section>
    </div>

    <aside class="side">
      <section class="panel">
        <div class="panel-title">&#x8BBE;&#x5907;&#x8FD0;&#x884C;&#x6982;&#x89C8; <span>M33 + M55</span></div>
        <div class="line"><span>&#x8BBE;&#x5907;&#x8FD0;&#x884C;&#x65F6;&#x95F4;</span><b id="uptime">--</b></div>
        <div class="line"><span>&#x5171;&#x4EAB;&#x6570;&#x636E;&#x5E8F;&#x53F7;</span><b id="sharedSeq">--</b></div>
        <div class="line"><span>&#x5FC3;&#x7387;&#x8840;&#x6C27;&#x66F4;&#x65B0;</span><b id="vitalAge">--</b></div>
        <div class="line"><span>&#x6709;&#x6548;&#x6570;&#x636E;&#x6807;&#x5FD7;</span><b id="validFlags">--</b></div>
        <div class="line"><span>&#x52A0;&#x901F;&#x5EA6; X</span><b id="accX">--</b></div>
        <div class="line"><span>&#x52A0;&#x901F;&#x5EA6; Y</span><b id="accY">--</b></div>
        <div class="line"><span>&#x52A0;&#x901F;&#x5EA6; Z</span><b id="accZ">--</b></div>
      </section>

      <section class="panel">
        <div class="panel-title">&#x6570;&#x636E;&#x94FE;&#x8DEF; <span>&#x6F14;&#x793A;&#x6D41;&#x7A0B;</span></div>
        <div class="timeline">
          <div class="step"><i>1</i><div><strong>M33 &#x4F20;&#x611F;&#x91C7;&#x96C6;</strong><span>MAX30102, AHT20, LSM6DS3TR &#x548C;&#x7535;&#x6C60;&#x6570;&#x636E;&#x5B9E;&#x65F6;&#x66F4;&#x65B0;&#x3002;</span></div></div>
          <div class="step"><i>2</i><div><strong>M55 &#x754C;&#x9762;&#x4E0E;&#x4E0A;&#x4F20;</strong><span>LVGL &#x663E;&#x793A;&#x533B;&#x7597;&#x754C;&#x9762;&#xFF0C;&#x5E76;&#x5C06;&#x5065;&#x5EB7;&#x6570;&#x636E; POST &#x5230;&#x4E91;&#x7AEF;&#x3002;</span></div></div>
          <div class="step"><i>3</i><div><strong>&#x672C;&#x5730;&#x4E91;&#x7AEF;&#x770B;&#x677F;</strong><span>&#x7535;&#x8111;&#x63A5;&#x6536; /api/health &#x6570;&#x636E;&#xFF0C;&#x81EA;&#x52A8;&#x8BB0;&#x5F55;&#x5E76;&#x53EF;&#x89C6;&#x5316;&#x3002;</span></div></div>
        </div>
      </section>

      <section class="panel">
        <div class="panel-title">&#x6F14;&#x793A;&#x63D0;&#x793A; <span>&#x73B0;&#x573A;&#x68C0;&#x67E5;</span></div>
        <div class="line"><span>&#x4E91;&#x7AEF;&#x9875;&#x9762;</span><b>http://YOUR_SERVER_IP</b></div>
        <div class="line"><span>&#x677F;&#x5B50;&#x4E0A;&#x4F20;</span><b>health_cloud send</b></div>
        <div class="line"><span>&#x7F51;&#x7EDC;&#x6D4B;&#x8BD5;</span><b>ping &#x7535;&#x8111;IP</b></div>
      </section>
    </aside>
  </section>
</main>
<script>
  function valueOf(row, key) {
    const value = Number(row && row[key]);
    return Number.isFinite(value) ? value : null;
  }
  function setText(id, text) {
    const el = document.getElementById(id);
    if (el) el.textContent = text;
  }
  function setBar(id, pct) {
    const el = document.getElementById(id);
    if (el) el.style.setProperty("--w", `${Math.max(0, Math.min(100, pct || 0))}%`);
  }
  function fmt(value, digits = 0) {
    const number = Number(value);
    if (!Number.isFinite(number)) return "--";
    return number.toFixed(digits);
  }
  function fmtUptime(ms) {
    const total = Math.max(0, Math.floor(Number(ms || 0) / 1000));
    const h = Math.floor(total / 3600);
    const m = Math.floor((total % 3600) / 60);
    const s = total % 60;
    return `${h}h ${String(m).padStart(2, "0")}m ${String(s).padStart(2, "0")}s`;
  }
  function batteryVoltage(mv) {
    const value = Number(mv);
    return Number.isFinite(value) ? (value / 1000).toFixed(2) : "--";
  }
  function batteryPercent(mv) {
    const value = Number(mv);
    if (!Number.isFinite(value)) return null;
    return Math.max(0, Math.min(100, (value - 3300) * 100 / 900));
  }
  function motionMagnitude(row) {
    const x = valueOf(row, "acc_x_mg") || 0;
    const y = valueOf(row, "acc_y_mg") || 0;
    const z = valueOf(row, "acc_z_mg") || 0;
    const mag = Math.sqrt(x * x + y * y + z * z) / 1000;
    return Number.isFinite(mag) ? mag : null;
  }
  function vitalValid(row) {
    if (!row) return false;
    const flags = Number(row.valid_flags || 0);
    const hr = valueOf(row, "heart_rate_bpm");
    const spo2 = valueOf(row, "spo2_pct");
    return Boolean(flags & 4) && Number(row.hr_spo2_updated_ms || 0) > 0 &&
           hr != null && spo2 != null && hr > 0 && spo2 > 0;
  }
  function healthScore(latest) {
    const hasVitals = vitalValid(latest);
    const hr = hasVitals ? valueOf(latest, "heart_rate_bpm") : null;
    const spo2 = hasVitals ? valueOf(latest, "spo2_pct") : null;
    const temp = valueOf(latest, "temperature_c");
    const humi = valueOf(latest, "humidity_pct");
    if (hr == null && spo2 == null && temp == null && humi == null) return null;
    let score = 88;
    if (hr != null) score -= Math.min(22, Math.abs(hr - 78) * .45);
    if (spo2 != null && spo2 < 96) score -= (96 - spo2) * 7;
    if (temp != null && (temp < 18 || temp > 32)) score -= 6;
    if (humi != null && (humi < 30 || humi > 70)) score -= 5;
    return Math.max(0, Math.min(99, Math.round(score)));
  }
  function updateStatus(latest) {
    const hasVitals = vitalValid(latest);
    const hr = hasVitals ? valueOf(latest, "heart_rate_bpm") : null;
    const spo2 = hasVitals ? valueOf(latest, "spo2_pct") : null;
    const temp = valueOf(latest, "temperature_c");
    const humi = valueOf(latest, "humidity_pct");
    const score = healthScore(latest);
    setText("hrStatus", hr == null ? "--" : (hr >= 55 && hr <= 120 ? "骞崇ǔ" : "闇€鍏虫敞"));
    setText("spo2Status", spo2 == null ? "--" : (spo2 >= 95 ? "鑹ソ" : "鍋忎綆"));
    setText("envStatus", temp == null || humi == null ? "--" : (temp >= 18 && temp <= 32 && humi >= 30 && humi <= 70 ? "閫傚疁" : "娉㈠姩"));
    setText("hrHint", hr == null ? "绛夊緟閲囬泦" : (hr >= 55 && hr <= 120 ? "鐢熷懡浣撳緛骞崇ǔ" : "寤鸿澶嶆祴"));
    setText("spo2Hint", spo2 == null ? "绛夊緟閲囬泦" : (spo2 >= 95 ? "琛€姘х姸鎬佽壇濂? : "寤鸿澶圭揣鎵嬫寚澶嶆祴"));
    setText("healthScore", score == null ? "--" : score);
    document.getElementById("scoreRing").style.setProperty("--score", score == null ? 0 : score);
  }
  function renderLatest(latest, count) {
    const motion = motionMagnitude(latest);
    const batPct = batteryPercent(latest.battery_mv);
    const hasVitals = vitalValid(latest);
    const hr = hasVitals ? Number(latest.heart_rate_bpm) : null;
    const spo2 = hasVitals ? Number(latest.spo2_pct) : null;
    setText("heart_rate_bpm", hasVitals ? fmt(hr) : "--");
    setText("spo2_pct", hasVitals ? fmt(spo2) : "--");
    setText("temperature_c", fmt(latest.temperature_c, 1));
    setText("humidity_pct", fmt(latest.humidity_pct, 1));
    setText("battery_v", batteryVoltage(latest.battery_mv));
    setText("motion_mag", fmt(motion, 2));
    setText("deviceName", latest.device ? `device ${latest.device}` : "device --");
    setText("uptime", latest.uptime_ms == null ? "--" : fmtUptime(latest.uptime_ms));
    setText("sharedSeq", latest.shared_seq ?? "--");
    setText("vitalAge", hasVitals ? `${latest.hr_spo2_updated_ms} ms` : "\u5f85\u68c0\u6d4b");
    setText("validFlags", latest.valid_flags == null ? "--" : `0x${Number(latest.valid_flags).toString(16)}`);
    setText("accX", latest.acc_x_mg == null ? "--" : `${latest.acc_x_mg} mg`);
    setText("accY", latest.acc_y_mg == null ? "--" : `${latest.acc_y_mg} mg`);
    setText("accZ", latest.acc_z_mg == null ? "--" : `${latest.acc_z_mg} mg`);
    setText("updatedAt", latest.server_time ? `鏈€杩戞洿鏂?${latest.server_time}` : "鏈€杩戞洿鏂?--");
    setText("recordCount", `${count} 鏉¤褰昤);
    setText("batteryHint", batPct == null ? "鐢垫簮鐘舵€? : `浼扮畻鐢甸噺 ${Math.round(batPct)}%`);
    setBar("hrBar", hasVitals ? Math.max(0, Math.min(100, (hr - 40) * 100 / 110)) : 0);
    setBar("spo2Bar", hasVitals ? Math.max(0, Math.min(100, (spo2 - 88) * 100 / 12)) : 0);
    setBar("tempBar", Math.max(0, Math.min(100, (Number(latest.temperature_c || 0) - 10) * 100 / 30)));
    setBar("humiBar", Math.max(0, Math.min(100, Number(latest.humidity_pct || 0))));
    setBar("batteryBar", batPct);
    setBar("motionBar", motion == null ? 0 : motion * 55);
    updateStatus(latest);

    const live = Boolean(latest.server_time);
    document.getElementById("liveDot").classList.toggle("live", live);
    setText("liveText", live ? "璁惧鍦ㄧ嚎" : "绛夊緟璁惧");
    setText("uploadStatus", live ? "鎺ユ敹姝ｅ父" : "绛夊緟涓婁紶");
  }
  function renderTable(records) {
    const body = document.getElementById("historyBody");
    if (!records.length) {
      body.innerHTML = '<tr><td colspan="7">绛夊緟璁惧涓婁紶...</td></tr>';
      return;
    }
    body.innerHTML = records.slice(-22).reverse().map(row => `
      <tr>
        <td>${row.server_time || "--"}</td>
        <td><span class="tag">${vitalValid(row) ? fmt(row.heart_rate_bpm) : "--"} BPM</span></td>
        <td>${vitalValid(row) ? fmt(row.spo2_pct) : "--"} %</td>
        <td>${fmt(row.temperature_c, 1)} 鈩?/td>
        <td>${fmt(row.humidity_pct, 1)} %</td>
        <td>${batteryVoltage(row.battery_mv)} V</td>
        <td>${row.acc_x_mg ?? "--"}, ${row.acc_y_mg ?? "--"}, ${row.acc_z_mg ?? "--"}</td>
      </tr>
    `).join("");
  }
  function drawTrend(records) {
    const canvas = document.getElementById("trendCanvas");
    const ctx = canvas.getContext("2d");
    const w = canvas.width;
    const h = canvas.height;
    ctx.clearRect(0, 0, w, h);
    ctx.fillStyle = "#fbfefd";
    ctx.fillRect(0, 0, w, h);
    const pad = { left: 46, right: 18, top: 24, bottom: 38 };
    const plotW = w - pad.left - pad.right;
    const plotH = h - pad.top - pad.bottom;
    ctx.strokeStyle = "#e0eded";
    ctx.lineWidth = 1;
    for (let i = 0; i <= 4; i++) {
      const y = pad.top + (plotH * i / 4);
      ctx.beginPath();
      ctx.moveTo(pad.left, y);
      ctx.lineTo(w - pad.right, y);
      ctx.stroke();
    }
    if (records.length < 2) {
      ctx.fillStyle = "#607783";
      ctx.textAlign = "center";
      ctx.font = "15px Segoe UI, Microsoft YaHei, Arial";
      ctx.fillText("绛夊緟鏇村鍋ュ悍鏁版嵁涓婁紶", w / 2, h / 2);
      return;
    }
    const series = [
      { key: "heart_rate_bpm", name: "蹇冪巼", color: "#e34d64" },
      { key: "spo2_pct", name: "琛€姘?, color: "#3977e7" },
      { key: "temperature_c", name: "娓╁害", color: "#d59221" },
      { key: "humidity_pct", name: "婀垮害", color: "#00a7a7" },
    ];
    const all = series.flatMap(s => records.map(r => valueOf(r, s.key)).filter(v => v != null));
    let min = Math.min(...all);
    let max = Math.max(...all);
    if (!Number.isFinite(min) || !Number.isFinite(max)) return;
    if (max - min < 1) { max += 1; min -= 1; }
    min = Math.floor(min - 2);
    max = Math.ceil(max + 2);
    const scaleY = value => pad.top + plotH - ((value - min) / (max - min)) * plotH;
    ctx.font = "12px Segoe UI, Microsoft YaHei, Arial";
    ctx.fillStyle = "#607783";
    ctx.textAlign = "right";
    ctx.fillText(max, pad.left - 8, pad.top + 4);
    ctx.fillText(min, pad.left - 8, pad.top + plotH);
    series.forEach((item, idx) => {
      ctx.strokeStyle = item.color;
      ctx.lineWidth = 2.5;
      ctx.beginPath();
      let started = false;
      records.forEach((row, i) => {
        const value = valueOf(row, item.key);
        if (value == null) return;
        const x = pad.left + (records.length === 1 ? 0 : (plotW * i / (records.length - 1)));
        const y = scaleY(value);
        if (!started) { ctx.moveTo(x, y); started = true; }
        else { ctx.lineTo(x, y); }
      });
      ctx.stroke();
      const lx = pad.left + idx * 92;
      ctx.fillStyle = item.color;
      ctx.fillRect(lx, h - 22, 22, 4);
      ctx.fillStyle = "#405760";
      ctx.textAlign = "left";
      ctx.fillText(item.name, lx + 28, h - 18);
    });
  }
  async function refresh() {
    try {
      const response = await fetch("/api/history", { cache: "no-store" });
      const records = await response.json();
      const latest = records[records.length - 1] || {};
      renderLatest(latest, records.length);
      renderTable(records);
      drawTrend(records.slice(-100));
    } catch (error) {
      setText("uploadStatus", "椤甸潰鍒锋柊澶辫触");
    }
  }
  refresh();
  setInterval(refresh, 3000);
</script>
</body>
</html>"""


class Handler(BaseHTTPRequestHandler):
    def _send(self, status, body, content_type="application/json"):
        data = body.encode("utf-8") if isinstance(body, str) else body
        self.send_response(status)
        self.send_header("Content-Type", content_type)
        self.send_header("Content-Length", str(len(data)))
        self.send_header("Access-Control-Allow-Origin", "*")
        if content_type.startswith("text/html") or content_type.startswith("application/json"):
            self.send_header("Cache-Control", "no-store, max-age=0")
        self.end_headers()
        self.wfile.write(data)

    def do_GET(self):
        path = urlparse(self.path).path
        if path == "/":
            self._send(200, render_index(), "text/html; charset=utf-8")
        elif path.startswith("/assets/"):
            name = os.path.basename(path)
            asset_path = os.path.join(ASSET_DIR, name)
            if not os.path.isfile(asset_path):
                self._send(404, json.dumps({"error": "asset not found"}))
                return
            with open(asset_path, "rb") as f:
                body = f.read()
            content_type = mimetypes.guess_type(asset_path)[0] or "application/octet-stream"
            self._send(200, body, content_type)
        elif path == "/api/latest":
            records = load_latest(1)
            self._send(200, json.dumps(records[-1] if records else {}, ensure_ascii=False))
        elif path == "/api/history":
            self._send(200, json.dumps(load_latest(240), ensure_ascii=False))
        elif path == "/healthz":
            self._send(200, json.dumps({"ok": True}, ensure_ascii=False))
        else:
            self._send(404, json.dumps({"error": "not found"}))

    def do_POST(self):
        path = urlparse(self.path).path
        if path != "/api/health":
            self._send(404, json.dumps({"error": "not found"}))
            return

        if UPLOAD_TOKEN:
            token = self.headers.get("X-Health-Token", "")
            if token != UPLOAD_TOKEN:
                self._send(401, json.dumps({"error": "unauthorized"}))
                return

        length = int(self.headers.get("Content-Length", "0"))
        if length <= 0 or length > MAX_BODY:
            self._send(400, json.dumps({"error": "bad content length"}))
            return

        try:
            payload = self.rfile.read(length).decode("utf-8")
            record = json.loads(payload)
        except Exception as exc:
            self._send(400, json.dumps({"error": str(exc)}))
            return

        saved = append_record(record)
        print(f"[{saved['server_time']}] {json.dumps(record, ensure_ascii=False)}")
        self._send(200, json.dumps({"ok": True}, ensure_ascii=False))

    def log_message(self, fmt, *args):
        return


if __name__ == "__main__":
    os.makedirs(DATA_DIR, exist_ok=True)
    os.makedirs(ASSET_DIR, exist_ok=True)
    print(f"Health cloud receiver listening on http://{HOST}:{PORT}")
    print(f"Upload token: {'enabled' if UPLOAD_TOKEN else 'disabled'}")
    print(f"Data files: {JSONL_PATH} / {CSV_PATH}")
    ThreadingHTTPServer((HOST, PORT), Handler).serve_forever()


