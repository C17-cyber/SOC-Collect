"""Genere les SVG animes du README dans le dossier donne : python assets/generer_svg.py assets"""
import random
import sys
from pathlib import Path
from xml.sax.saxutils import escape

OUT = Path(sys.argv[1])
OUT.mkdir(parents=True, exist_ok=True)
random.seed(17)

MONO = "'JetBrains Mono','Fira Code','Cascadia Code',Consolas,'DejaVu Sans Mono','Courier New',monospace"
RED = "#ff1f3d"
RED2 = "#b3001b"
BG = "#07080a"

# ---------------------------------------------------------------------------
# 1. BANNIÈRE
# ---------------------------------------------------------------------------
def banner():
    W, H = 1200, 430
    glyphs = "01ABCDEF#$%&*+<>/\\|=ALERTCRITWARNINFOSOC7000TCPBUSYACCEPTMUTEX"
    cols = []
    for i in range(46):
        x = 10 + i * 26 + random.randint(-4, 4)
        n = random.randint(10, 22)
        chars = [random.choice(glyphs) for _ in range(n)]
        dur = random.uniform(5.5, 12.0)
        delay = -random.uniform(0, dur)
        op = random.uniform(0.18, 0.55)
        tspans = "".join(
            f'<tspan x="{x}" dy="18" fill-opacity="{max(0.08, (k + 1) / n):.2f}">{escape(c)}</tspan>'
            for k, c in enumerate(chars)
        )
        last = f'<tspan x="{x}" dy="18" fill="#ffffff">{escape(random.choice(glyphs))}</tspan>'
        cols.append(
            f'<text class="rain" style="animation-duration:{dur:.2f}s;animation-delay:{delay:.2f}s;opacity:{op:.2f}" '
            f'y="0">{tspans}{last}</text>'
        )
    rain = "\n    ".join(cols)

    # Radar : quelques échos qui clignotent.
    blips = []
    for _ in range(7):
        import math
        a = random.uniform(0, 2 * math.pi)
        r = random.uniform(18, 70)
        bx, by = 1040 + r * math.cos(a), 215 + r * math.sin(a)
        d = random.uniform(0, 4)
        blips.append(f'<circle class="blip" cx="{bx:.1f}" cy="{by:.1f}" r="3" style="animation-delay:{d:.2f}s"/>')
    blips = "\n      ".join(blips)

    svg = f'''<svg xmlns="http://www.w3.org/2000/svg" width="{W}" height="{H}" viewBox="0 0 {W} {H}" role="img" aria-label="SOC-COLLECT - Secure Multithreaded TCP Server">
  <title>SOC-COLLECT - Secure Multithreaded TCP Server</title>
  <defs>
    <radialGradient id="glow" cx="50%" cy="48%" r="60%">
      <stop offset="0%" stop-color="#3a0009" stop-opacity="0.95"/>
      <stop offset="55%" stop-color="#12030a" stop-opacity="0.9"/>
      <stop offset="100%" stop-color="{BG}" stop-opacity="1"/>
    </radialGradient>
    <linearGradient id="scan" x1="0" y1="0" x2="0" y2="1">
      <stop offset="0%" stop-color="{RED}" stop-opacity="0"/>
      <stop offset="50%" stop-color="{RED}" stop-opacity="0.35"/>
      <stop offset="100%" stop-color="{RED}" stop-opacity="0"/>
    </linearGradient>
    <linearGradient id="sweep" x1="0" y1="0" x2="1" y2="0">
      <stop offset="0%" stop-color="{RED}" stop-opacity="0"/>
      <stop offset="100%" stop-color="{RED}" stop-opacity="0.55"/>
    </linearGradient>
    <pattern id="grid" width="40" height="40" patternUnits="userSpaceOnUse">
      <path d="M40 0H0V40" fill="none" stroke="{RED}" stroke-opacity="0.09" stroke-width="1"/>
    </pattern>
    <pattern id="crt" width="4" height="4" patternUnits="userSpaceOnUse">
      <rect width="4" height="2" fill="#000" fill-opacity="0.28"/>
    </pattern>
    <filter id="neon" x="-20%" y="-50%" width="140%" height="200%">
      <feGaussianBlur stdDeviation="6" result="b"/>
      <feMerge><feMergeNode in="b"/><feMergeNode in="SourceGraphic"/></feMerge>
    </filter>
    <clipPath id="typeclip"><rect class="typer" x="300" y="268" width="0" height="40"/></clipPath>
  </defs>
  <style>
    .rain {{ font: 700 15px {MONO}; fill: {RED}; animation: fall linear infinite; }}
    @keyframes fall {{ from {{ transform: translateY(-460px); }} to {{ transform: translateY({H + 40}px); }} }}
    .gridmove {{ animation: gridmove 6s linear infinite; }}
    @keyframes gridmove {{ from {{ transform: translateY(0); }} to {{ transform: translateY(40px); }} }}
    .scanbar {{ animation: scanbar 4.5s cubic-bezier(.4,0,.6,1) infinite; }}
    @keyframes scanbar {{ 0% {{ transform: translateY(-120px); }} 100% {{ transform: translateY({H + 20}px); }} }}
    .title {{ font: 900 92px {MONO}; letter-spacing: 6px; }}
    .g1 {{ fill: {RED}; mix-blend-mode: screen; animation: g1 3.2s steps(1) infinite; }}
    .g2 {{ fill: #00e5ff; opacity: .55; mix-blend-mode: screen; animation: g2 3.2s steps(1) infinite; }}
    .main {{ fill: #f5f5f7; animation: flick 6s infinite; }}
    @keyframes g1 {{ 0%,86%,100% {{ transform: translate(0,0); opacity: 0; }} 87% {{ transform: translate(-7px,2px); opacity: 1; }} 89% {{ transform: translate(5px,-3px); opacity: 1; }} 91% {{ transform: translate(-3px,0); opacity: 1; }} 93% {{ transform: translate(0,0); opacity: 0; }} }}
    @keyframes g2 {{ 0%,86%,100% {{ transform: translate(0,0); opacity: 0; }} 87% {{ transform: translate(6px,-2px); opacity: .6; }} 89% {{ transform: translate(-4px,3px); opacity: .6; }} 91% {{ transform: translate(3px,0); opacity: .6; }} 93% {{ transform: translate(0,0); opacity: 0; }} }}
    @keyframes flick {{ 0%,45%,47%,49%,100% {{ opacity: 1; }} 46%,48% {{ opacity: .35; }} }}
    .slice {{ animation: slice 3.2s steps(1) infinite; }}
    @keyframes slice {{ 0%,86%,94%,100% {{ transform: translateX(0); opacity: 0; }} 88% {{ transform: translateX(18px); opacity: 1; }} 90% {{ transform: translateX(-14px); opacity: 1; }} 92% {{ transform: translateX(8px); opacity: 1; }} }}
    .typer {{ animation: typer 7s steps(31) infinite; }}
    @keyframes typer {{ 0% {{ width: 0; }} 45%,92% {{ width: 660px; }} 100% {{ width: 0; }} }}
    .sub {{ font: 700 26px {MONO}; fill: {RED}; letter-spacing: 5px; }}
    .cursor {{ fill: {RED}; animation: blink 1s steps(1) infinite, curs 7s steps(31) infinite; }}
    @keyframes curs {{ 0% {{ transform: translateX(0); }} 45%,92% {{ transform: translateX(642px); }} 100% {{ transform: translateX(0); }} }}
    @keyframes blink {{ 50% {{ opacity: 0; }} }}
    .hud {{ font: 600 13px {MONO}; fill: #c9ccd1; letter-spacing: 2px; }}
    .hudr {{ font: 700 13px {MONO}; fill: {RED}; letter-spacing: 2px; }}
    .dot {{ fill: {RED}; animation: pulse 1.4s ease-in-out infinite; transform-origin: 72px 392px; }}
    @keyframes pulse {{ 0%,100% {{ opacity: 1; transform: scale(1); }} 50% {{ opacity: .25; transform: scale(1.8); }} }}
    .sweep {{ animation: spin 4s linear infinite; transform-origin: 1040px 215px; }}
    @keyframes spin {{ to {{ transform: rotate(360deg); }} }}
    .blip {{ fill: {RED}; opacity: 0; animation: blip 4s ease-out infinite; }}
    @keyframes blip {{ 0% {{ opacity: 0; }} 8% {{ opacity: 1; }} 60%,100% {{ opacity: 0; }} }}
    .ring {{ fill: none; stroke: {RED}; stroke-opacity: .35; }}
    .ping {{ fill: none; stroke: {RED}; stroke-width: 2; animation: ping 3s ease-out infinite; transform-origin: 160px 215px; }}
    @keyframes ping {{ 0% {{ transform: scale(.2); opacity: .9; }} 100% {{ transform: scale(2.6); opacity: 0; }} }}
    .hex {{ font: 600 11px {MONO}; fill: {RED}; opacity: .55; }}
    .ticker {{ animation: ticker 18s linear infinite; }}
    @keyframes ticker {{ from {{ transform: translateX(0); }} to {{ transform: translateX(-1200px); }} }}
    .bar {{ fill: {RED}; animation: eq 1.2s ease-in-out infinite; transform-box: fill-box; transform-origin: bottom; }}
    @keyframes eq {{ 0%,100% {{ transform: scaleY(.25); }} 50% {{ transform: scaleY(1); }} }}
  </style>

  <rect width="{W}" height="{H}" fill="{BG}"/>
  <rect width="{W}" height="{H}" fill="url(#glow)"/>
  <g class="gridmove"><rect y="-40" width="{W}" height="{H + 80}" fill="url(#grid)"/></g>

  <!-- pluie de caractères -->
  <g>
    {rain}
  </g>
  <rect width="{W}" height="{H}" fill="{BG}" fill-opacity="0.45"/>

  <!-- radar gauche : ping réseau -->
  <g>
    <circle class="ring" cx="160" cy="215" r="34"/>
    <circle class="ring" cx="160" cy="215" r="64"/>
    <circle class="ping" cx="160" cy="215" r="34"/>
    <circle class="ping" cx="160" cy="215" r="34" style="animation-delay:1.5s"/>
    <circle cx="160" cy="215" r="5" fill="{RED}" filter="url(#neon)"/>
    <text class="hudr" x="160" y="312" text-anchor="middle">LISTEN :7000</text>
  </g>

  <!-- radar droit : balayage -->
  <g>
    <circle class="ring" cx="1040" cy="215" r="28"/>
    <circle class="ring" cx="1040" cy="215" r="56"/>
    <circle class="ring" cx="1040" cy="215" r="84"/>
    <path class="ring" d="M956 215H1124M1040 131V299"/>
    <g class="sweep"><path d="M1040 215 L1124 215 A84 84 0 0 0 1099.4 155.6 Z" fill="url(#sweep)"/></g>
    <g>
      {blips}
    </g>
    <text class="hudr" x="1040" y="324" text-anchor="middle">THREAT SCAN</text>
  </g>

  <!-- titre glitch -->
  <g text-anchor="middle">
    <text class="title g2" x="600" y="225">SOC-COLLECT</text>
    <text class="title g1" x="600" y="225">SOC-COLLECT</text>
    <text class="title main" x="600" y="225" filter="url(#neon)">SOC-COLLECT</text>
    <g class="slice"><rect x="330" y="186" width="540" height="10" fill="{RED}" fill-opacity=".85"/></g>
    <g class="slice" style="animation-delay:.35s"><rect x="380" y="210" width="420" height="5" fill="#ffffff" fill-opacity=".7"/></g>
  </g>

  <!-- sous-titre tapé -->
  <g clip-path="url(#typeclip)">
    <text class="sub" x="302" y="297">SECURE MULTITHREADED TCP SERVER</text>
  </g>
  <rect class="cursor" x="304" y="276" width="14" height="26"/>

  <!-- coins HUD -->
  <g fill="none" stroke="{RED}" stroke-width="3">
    <path d="M24 64V24H64"/><path d="M1136 24H1176V64"/>
    <path d="M24 366V406H64"/><path d="M1176 366V406H1136"/>
  </g>
  <text class="hud" x="84" y="44">ESGI LYON // BACHELOR 3 // 2026-2027</text>
  <text class="hudr" x="1116" y="44" text-anchor="end">THEME A // SOC</text>
  <circle class="dot" cx="72" cy="392" r="6"/>
  <text class="hudr" x="86" y="397">LIVE // MONITORING ALERTS</text>
  <text class="hud" x="1116" y="397" text-anchor="end">C // POSIX SOCKETS // PTHREADS</text>

  <!-- égaliseur -->
  <g transform="translate(540 330)">
    {"".join(f'<rect class="bar" x="{i*10}" y="0" width="6" height="26" style="animation-delay:{(i*0.13)%1.2:.2f}s"/>' for i in range(12))}
  </g>

  <!-- bandeau défilant -->
  <g opacity=".75">
    <g class="ticker">
      <text class="hex" x="0" y="80">{escape(("HELLO SOC-Collect v1 :: ALERT CRIT ids-01 ransomware :: OK 1 :: STATS total=1 :: BUSY :: ERR 413 LINE_TOO_LONG :: ERR 408 TIMEOUT :: BYE :: ") * 2)}</text>
    </g>
  </g>

  <!-- balayage CRT -->
  <g class="scanbar"><rect y="0" width="{W}" height="120" fill="url(#scan)"/></g>
  <rect width="{W}" height="{H}" fill="url(#crt)"/>
  <rect x="1" y="1" width="{W - 2}" height="{H - 2}" fill="none" stroke="{RED}" stroke-opacity=".5" rx="14"/>
</svg>
'''
    (OUT / "banner.svg").write_text(svg, encoding="utf-8")


# ---------------------------------------------------------------------------
# 2. TERMINAL ANIMÉ (session réelle : formats identiques au serveur)
# ---------------------------------------------------------------------------
def terminal():
    lines = [
        ("cmd", "$ make && ./serveur 7000 4"),
        ("log", "2026-12-07T14:03:00 [INFO] s=- - START port=7000 max_clients=4 max_par_ip=0 pid=4242"),
        ("cmd", "$ ./client 127.0.0.1 7000"),
        ("srv", "HELLO SOC-Collect v1"),
        ("in",  "> ALERT CRIT edr-07 Ransomware detecte sur SRV-FILE-02"),
        ("ok",  "OK 1"),
        ("in",  "> ALERT WARN fw_dmz Scan de ports depuis 203.0.113.9"),
        ("ok",  "OK 2"),
        ("in",  "> STATS"),
        ("srv", "STATS total=2 info=0 warn=1 crit=1 actifs=1"),
        ("in",  "> ALERT DEBUG ids-01 test"),
        ("err", "ERR 400 BAD_LEVEL"),
        ("in",  "> LAST 2"),
        ("srv", "#1 2026-12-07T14:03:12 CRIT edr-07 127.0.0.1:51368 Ransomware detecte..."),
        ("srv", "#2 2026-12-07T14:03:19 WARN fw_dmz 127.0.0.1:51368 Scan de ports..."),
        ("srv", "END"),
        ("in",  "> QUIT"),
        ("srv", "BYE"),
        ("log", "2026-12-07T14:03:41 [WARN] s=6 127.0.0.1:51380 BUSY refuse (serveur plein)"),
    ]
    W = 980
    LH = 21
    top = 58
    H = top + LH * len(lines) + 30
    CW = 8.4  # largeur approx. d'un caractère à 14px
    total = 26.0
    t = 0.6
    styles = []
    body = []
    colors = {"cmd": "#f5f5f7", "log": "#7d828c", "srv": "#e6e6e6", "in": RED, "ok": "#39ff88", "err": "#ff5f6d"}
    for i, (kind, txt) in enumerate(lines):
        y = top + LH * (i + 1)
        n = len(txt)
        typing = kind in ("cmd", "in")
        dur = n * 0.035 if typing else 0.12
        start, end = t / total * 100, (t + dur) / total * 100
        steps = n if typing else 1
        styles.append(
            f"@keyframes l{i} {{ 0%,{start:.2f}% {{ transform: translateX(0); }} "
            f"{end:.2f}%,96% {{ transform: translateX({n * CW + 40:.0f}px); }} 100% {{ transform: translateX(0); }} }}\n"
            f"    .l{i} {{ animation: l{i} {total}s steps({steps * 3}) infinite; }}"
        )
        body.append(
            f'<text x="22" y="{y}" fill="{colors[kind]}" class="t{" b" if kind in ("in","err","ok") else ""}">{escape(txt)}</text>'
            f'<rect class="l{i}" x="20" y="{y - 16}" width="{W - 30}" height="{LH}" fill="#0b0c10"/>'
        )
        t += dur + (0.55 if typing else 0.35)
    style = "\n    ".join(styles)
    svg = f'''<svg xmlns="http://www.w3.org/2000/svg" width="{W}" height="{H}" viewBox="0 0 {W} {H}" role="img" aria-label="Session SOC-Collect animee">
  <title>Session SOC-Collect : banniere, ALERT, STATS, LAST, QUIT, BUSY</title>
  <style>
    .t {{ font: 500 14px {MONO}; white-space: pre; }}
    .b {{ font-weight: 700; }}
    .hdr {{ font: 700 13px {MONO}; fill: #c9ccd1; letter-spacing: 1px; }}
    .scan {{ animation: sc 5s linear infinite; }}
    @keyframes sc {{ from {{ transform: translateY(-60px); }} to {{ transform: translateY({H}px); }} }}
    .led {{ animation: led 1.2s steps(1) infinite; }}
    @keyframes led {{ 50% {{ opacity: .2; }} }}
    {style}
  </style>
  <defs>
    <linearGradient id="sg" x1="0" y1="0" x2="0" y2="1">
      <stop offset="0" stop-color="{RED}" stop-opacity="0"/><stop offset=".5" stop-color="{RED}" stop-opacity=".12"/><stop offset="1" stop-color="{RED}" stop-opacity="0"/>
    </linearGradient>
  </defs>
  <rect width="{W}" height="{H}" rx="12" fill="#0b0c10" stroke="{RED}" stroke-opacity=".55"/>
  <rect width="{W}" height="34" rx="12" fill="#15161b"/>
  <rect y="22" width="{W}" height="12" fill="#15161b"/>
  <circle cx="22" cy="17" r="6" fill="{RED}"/><circle cx="42" cy="17" r="6" fill="#7a0013"/><circle cx="62" cy="17" r="6" fill="#3d000a"/>
  <text class="hdr" x="{W/2}" y="22" text-anchor="middle">soc-analyst@esgi : ~/SOC-Collect</text>
  <circle class="led" cx="{W - 24}" cy="17" r="5" fill="{RED}"/>
  {"".join(body)}
  <g class="scan"><rect width="{W}" height="60" fill="url(#sg)"/></g>
</svg>
'''
    (OUT / "terminal.svg").write_text(svg, encoding="utf-8")


# ---------------------------------------------------------------------------
# 3. FLUX RÉSEAU (paquets, threads, BUSY)
# ---------------------------------------------------------------------------
def flux():
    W, H = 1200, 470
    probes = ["IDS", "FIREWALL", "ANTIVIRUS", "EDR", "PROXY"]
    parts = []
    paths = []
    for i, name in enumerate(probes):
        y = 70 + i * 82
        busy = i == 4
        col = RED if not busy else "#ff5f6d"
        parts.append(
            f'<g><rect x="30" y="{y - 24}" width="150" height="48" rx="8" fill="#101116" stroke="{col}" stroke-opacity=".8"/>'
            f'<text class="lbl" x="105" y="{y + 5}" text-anchor="middle">{name}</text></g>'
        )
        pid = f"p{i}"
        paths.append(f'<path id="{pid}" d="M180 {y} C 300 {y}, 330 235, 440 235" fill="none" stroke="{RED}" stroke-opacity=".25" stroke-dasharray="4 6"/>')
        if not busy:
            for k in range(2):
                parts.append(
                    f'<circle r="5" fill="{RED}" filter="url(#n)"><animateMotion dur="2.4s" begin="{i * 0.45 + k * 1.2:.2f}s" repeatCount="indefinite" rotate="auto"><mpath href="#{pid}"/></animateMotion></circle>'
                )
        else:
            parts.append(
                f'<circle r="6" fill="#ffffff"><animateMotion dur="3s" repeatCount="indefinite" keyPoints="0;1;0" keyTimes="0;0.5;1" calcMode="linear"><mpath href="#{pid}"/></animateMotion>'
                f'<animate attributeName="fill" values="#ffffff;#ffffff;{RED};{RED}" keyTimes="0;0.5;0.52;1" dur="3s" repeatCount="indefinite"/></circle>'
                f'<text class="busy" x="230" y="{y - 30}">BUSY</text>'
            )
    # threads
    th = []
    for j in range(4):
        y = 120 + j * 70
        th.append(f'<path id="t{j}" d="M600 235 C 650 235, 650 {y}, 700 {y} L 820 {y}" fill="none" stroke="{RED}" stroke-opacity=".3"/>')
        th.append(f'<rect x="700" y="{y - 20}" width="120" height="40" rx="6" fill="#101116" stroke="{RED}" stroke-opacity=".7"/>'
                  f'<text class="lbl s" x="760" y="{y + 5}" text-anchor="middle">thread #{j + 1}</text>'
                  f'<rect class="busybar" x="708" y="{y + 12}" width="104" height="3" fill="{RED}" style="animation-delay:{j * 0.4:.1f}s"/>')
        th.append(f'<circle r="4" fill="#ffffff"><animateMotion dur="2.4s" begin="{0.8 + j * 0.5:.1f}s" repeatCount="indefinite"><mpath href="#t{j}"/></animateMotion></circle>')
        th.append(f'<path id="e{j}" d="M820 {y} C 900 {y}, 900 160, 960 160" fill="none" stroke="{RED}" stroke-opacity=".18"/>')
        th.append(f'<path id="j{j}" d="M820 {y} C 900 {y}, 900 330, 960 330" fill="none" stroke="{RED}" stroke-opacity=".18"/>')
        th.append(f'<circle r="3" fill="{RED}"><animateMotion dur="2s" begin="{1.2 + j * 0.5:.1f}s" repeatCount="indefinite"><mpath href="#e{j}"/></animateMotion></circle>')
        th.append(f'<circle r="3" fill="#c9ccd1"><animateMotion dur="2s" begin="{1.5 + j * 0.5:.1f}s" repeatCount="indefinite"><mpath href="#j{j}"/></animateMotion></circle>')

    svg = f'''<svg xmlns="http://www.w3.org/2000/svg" width="{W}" height="{H}" viewBox="0 0 {W} {H}" role="img" aria-label="Flux SOC-Collect anime">
  <title>Sondes, accept(), threads, etat partage et journal</title>
  <style>
    .lbl {{ font: 700 14px {MONO}; fill: #f0f0f2; letter-spacing: 1px; }}
    .s {{ font-size: 12px; }}
    .cap {{ font: 600 12px {MONO}; fill: #8b9099; letter-spacing: 1px; }}
    .big {{ font: 800 18px {MONO}; fill: #ffffff; letter-spacing: 2px; }}
    .busy {{ font: 800 14px {MONO}; fill: {RED}; animation: bz 3s steps(1) infinite; }}
    @keyframes bz {{ 0%,49% {{ opacity: 0; }} 50%,85% {{ opacity: 1; }} 100% {{ opacity: 0; }} }}
    .core {{ animation: core 2s ease-in-out infinite; }}
    @keyframes core {{ 0%,100% {{ stroke-opacity: .5; }} 50% {{ stroke-opacity: 1; }} }}
    .lock {{ animation: lk 2.4s steps(1) infinite; }}
    @keyframes lk {{ 0%,40% {{ fill: {RED}; }} 41%,100% {{ fill: #3a3d45; }} }}
    .busybar {{ transform-box: fill-box; transform-origin: left; animation: bb 1.6s ease-in-out infinite; }}
    @keyframes bb {{ 0%,100% {{ transform: scaleX(.1); }} 50% {{ transform: scaleX(1); }} }}
    .gauge {{ transform-box: fill-box; transform-origin: left; animation: gg 6s ease-in-out infinite; }}
    @keyframes gg {{ 0% {{ transform: scaleX(.25); }} 40%,80% {{ transform: scaleX(1); }} 100% {{ transform: scaleX(.25); }} }}
    .logl {{ font: 500 10px {MONO}; fill: #9aa0a6; animation: up 4s linear infinite; }}
    @keyframes up {{ from {{ transform: translateY(0); }} to {{ transform: translateY(-60px); }} }}
  </style>
  <defs>
    <filter id="n" x="-100%" y="-100%" width="300%" height="300%"><feGaussianBlur stdDeviation="3" result="b"/><feMerge><feMergeNode in="b"/><feMergeNode in="SourceGraphic"/></feMerge></filter>
    <clipPath id="logclip"><rect x="962" y="300" width="208" height="74"/></clipPath>
  </defs>
  <rect width="{W}" height="{H}" rx="14" fill="{BG}" stroke="{RED}" stroke-opacity=".45"/>
  <text class="cap" x="30" y="30">SONDES (clients TCP)</text>
  <text class="cap" x="440" y="30">THREAD PRINCIPAL</text>
  <text class="cap" x="700" y="30">1 THREAD / CLIENT</text>
  <text class="cap" x="960" y="30">RESSOURCES PARTAGEES</text>
  {"".join(paths)}
  {"".join(parts)}
  <!-- accept -->
  <rect class="core" x="440" y="180" width="160" height="110" rx="10" fill="#140207" stroke="{RED}" stroke-width="2"/>
  <text class="big" x="520" y="214" text-anchor="middle">accept()</text>
  <text class="cap" x="520" y="236" text-anchor="middle">check-then-act</text>
  <rect x="460" y="252" width="120" height="10" rx="3" fill="#25262c"/>
  <rect class="gauge" x="460" y="252" width="120" height="10" rx="3" fill="{RED}"/>
  <text class="cap" x="520" y="280" text-anchor="middle">nb_clients / MAX</text>
  {"".join(th)}
  <!-- etat -->
  <rect x="960" y="110" width="210" height="100" rx="10" fill="#101116" stroke="{RED}"/>
  <text class="lbl" x="1065" y="140" text-anchor="middle">etat.c</text>
  <text class="cap" x="1065" y="162" text-anchor="middle">id / compteurs / LAST</text>
  <rect class="lock" x="1050" y="174" width="30" height="22" rx="3"/>
  <path d="M1055 174v-7a10 10 0 0 1 20 0v7" fill="none" stroke="#c9ccd1" stroke-width="3"/>
  <!-- journal -->
  <rect x="960" y="280" width="210" height="100" rx="10" fill="#101116" stroke="#c9ccd1" stroke-opacity=".6"/>
  <text class="lbl" x="1065" y="300" text-anchor="middle">soc.log + stderr</text>
  <g clip-path="url(#logclip)">
    <g class="logl">
      {"".join(f'<text x="968" y="{318 + k * 15}">{escape(s)}</text>' for k, s in enumerate(["[INFO] CONNECT", "[CRIT] ALERT id=1", "[WARN] BUSY refuse", "[WARN] LINE_TOO_LONG", "[INFO] DISCONNECT", "[WARN] TIMEOUT", "[INFO] CONNECT", "[CRIT] ALERT id=2", "[WARN] BUSY refuse", "[INFO] DISCONNECT"]))}
    </g>
  </g>
  <text class="cap" x="600" y="452" text-anchor="middle">un verrou a la fois : verrou_clients -&gt; verrou_etat -&gt; verrou_journal</text>
</svg>
'''
    (OUT / "flux.svg").write_text(svg, encoding="utf-8")


# ---------------------------------------------------------------------------
# 4. SÉPARATEUR ECG
# ---------------------------------------------------------------------------
def divider():
    W, H = 1200, 46
    pts = []
    x = 0
    while x < W:
        pts += [f"{x},23", f"{x + 70},23", f"{x + 80},16", f"{x + 90},23", f"{x + 100},23",
                f"{x + 106},3", f"{x + 114},43", f"{x + 120},23", f"{x + 150},23", f"{x + 162},18", f"{x + 176},23"]
        x += 200
    d = "M" + " L".join(pts)
    svg = f'''<svg xmlns="http://www.w3.org/2000/svg" width="{W}" height="{H}" viewBox="0 0 {W} {H}" role="img" aria-label="separateur">
  <style>
    .ecg {{ fill: none; stroke: {RED}; stroke-width: 2.2; stroke-linejoin: round; stroke-dasharray: 1400 1400; animation: draw 3.2s linear infinite; }}
    @keyframes draw {{ from {{ stroke-dashoffset: 1400; }} to {{ stroke-dashoffset: -1400; }} }}
    .base {{ fill: none; stroke: {RED}; stroke-opacity: .15; stroke-width: 1.2; }}
  </style>
  <defs><filter id="g" x="-5%" y="-100%" width="110%" height="300%"><feGaussianBlur stdDeviation="2.5" result="b"/><feMerge><feMergeNode in="b"/><feMergeNode in="SourceGraphic"/></feMerge></filter></defs>
  <path class="base" d="{d}"/>
  <path class="ecg" d="{d}" filter="url(#g)"/>
</svg>
'''
    (OUT / "divider.svg").write_text(svg, encoding="utf-8")


banner()
terminal()
flux()
divider()
print("ok")
