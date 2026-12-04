#!/usr/bin/env python3
# gen_webui.py - genera ../../pv_webui.h (la pagina web di controllo, tutta in una stringa) da:
#   webui_template.html   struttura, stile e codice della pagina
#   ../../pv_params.h     parametri: nome, minimo, massimo, curva, posizioni, valore predefinito (si legge la tabella vera)
#   ../../pv_ui.h         le sezioni dell'interfaccia sullo schermo (titoli, controlli, etichette): la pagina ha le stesse
# Uso:  python3 gen_webui.py [cartella dello sketch]
import re, json, sys, os
here = os.path.dirname(os.path.abspath(__file__))
src = sys.argv[1] if len(sys.argv) > 1 else os.path.join(here, "..", "..")
sys.path.insert(0, os.path.join(here, ".."))      # presetlib.py sta in tools/
from presetlib import load_params
ids, rows = load_params(os.path.join(src, "pv_params.h"))
ui = open(os.path.join(src, "pv_ui.h")).read()
CURVE = {"C_LINEAR": "L", "C_EXP": "E", "C_QUAD": "Q", "C_STEP": "S"}
P = [dict(n=r["name"], mn=r["mn"], mx=r["mx"], c=CURVE[r["curve"]], st=r["steps"], d=round(r["dflt"], 6), dt=1 if r["detent"] else 0) for r in rows]
NAMES = [i[2:] for i in ids]
item_re = re.compile(r'\{pv::P_(\w+),\s*"([^"]*)"\}')
sec_re = re.compile(r'\{"([^"]+)",\s*\d+,\s*\{((?:\{pv::P_\w+,\s*"[^"]*"\},?\s*)+)\}\}')
def table(name):
    m = re.search(r'static const (?:Fx)?Section %s\[\d*\] = \{(.*?)\n\};' % name, ui, re.S)
    assert m, name
    return [dict(t=s.group(1), items=[[a, b] for a, b in item_re.findall(s.group(2))]) for s in sec_re.finditer(m.group(1))]
row1, row2a, row2b, row3a, row3b, fx = table("ROW1"), table("ROW2A"), table("ROW2B"), table("ROW3A"), table("ROW3B"), table("FXSEC")
layout = dict(rows=[row1, [dict(t="SEQUENCER", items=[])] + row2a + row2b, row3a + row3b], fx=fx)
for sec in sum(layout["rows"], []) + fx:
    for n, _ in sec["items"]: assert n in NAMES, n

# ---- PROPHET-5 (SETTINGS -> SYNTH MODEL): le stesse sezioni di buildP5() in pv_ui.h, nello stesso ordine, con le larghezze dello schermo ----
P5K = {"P5_KNOB_I": "k", "P5_BTN_I": "b"}
P5G = {"0": 0, "P5G_NONE": 0, "P5G_SAW": "saw", "P5G_TRI": "tri", "P5G_SQR": "sqr"}
P5M = {"0": 0, "P5M_NONE": 0, "P5M_UNISON": "unison", "P5M_KBD": "kbd"}
p5item_re = re.compile(r'\{pv::P_(\w+),\s*"([^"]*)",\s*(\w+),\s*(\w+),\s*(\w+),\s*(\w+)\}')
def p5table(name):
    m = re.search(r'static const P5Item %s\[\] = \{(.*?)\};' % name, ui, re.S)
    assert m, name
    out = []
    for n, lab, kind, glyph, mode, above in p5item_re.findall(m.group(1)):
        assert n in NAMES, n
        out.append(dict(n=n, l=lab, k=P5K[kind], g=P5G[glyph], m=P5M[mode], a=1 if above not in ("0", "false") else 0))
    return out
bm = re.search(r'static void buildP5\(\) \{(.*?)\n\}', ui, re.S)
assert bm, "buildP5"
body = bm.group(1)
rows_p5 = {"P5_RA": [], "P5_RB": [], "P5_RC": []}
sec_call = re.compile(r'(?:w = )?p5Section\("([^"]+)",\s*(\d+),\s*(\d+),\s*(P5_R[ABC]),\s*(P5_\w+),\s*(\d+),\s*(true|false)\);(?:\s*p5Group\(w(?: \+ (\d+))?, w \+ (\d+), "([^"]+)")?')
for m in sec_call.finditer(body):
    t, x0, x1, row, tab, n, frame, ga, gb, gt = m.groups()
    items = p5table(tab)
    assert len(items) == int(n), tab
    sec = dict(t=t, w=int(x1) - int(x0), items=items)
    if gt: sec["grp"] = [int(ga or 0), int(gb), gt]
    rows_p5[row].append(sec)
prog = re.search(r'frames\[nFrames\+\+\] = \{(\d+), P5_RC \+ 6, (\d+), P5_ROW_H - 10, "PROGRAMMER"\}', body)
assert prog, "PROGRAMMER"
# il PROGRAMMER (display del preset e tasti) va dopo GLIDE, come sullo schermo; START/STOP del sequencer in alto a destra, dopo MASTER TUNE
rc = rows_p5["P5_RC"]; gi = [i for i, s in enumerate(rc) if s["t"] == "GLIDE"][0]
rc.insert(gi + 1, dict(t="PROGRAMMER", w=int(prog.group(2)), items=[], prog=1))
rows_p5["P5_RA"].append(dict(t="SEQUENCER", w=72, items=[], seq=1))
assert all(rows_p5.values()), rows_p5
layout["p5"] = [rows_p5["P5_RA"], rows_p5["P5_RB"], rows_p5["P5_RC"]]
mn = re.search(r'MODEL_NAME\[MODEL_N\] = \{([^}]*)\}', ui)
layout["models"] = re.findall(r'"([^"]+)"', mn.group(1))
tpl = open(os.path.join(here, "webui_template.html")).read()
js = lambda o: json.dumps(o, separators=(",", ":"))
page = (tpl.replace("/*PARAMS*/", "const P = %s;" % js(P)).replace("/*IDS*/", "const NAMES = %s; const ID = {}; NAMES.forEach(function (n, i) { ID[n] = i; });" % js(NAMES))
           .replace("/*LAYOUT*/", "const LAYOUT = %s;" % js(layout)))
assert "PVAPP" not in page
out = os.path.join(src, "pv_webui.h")
with open(out, "w") as f:
    f.write("// pv_webui.h - La pagina web di controllo (tutto lo stato del sintetizzatore in una pagina). GENERATO da tools/webui/gen_webui.py.\n"
            "// Non si modifica a mano: si cambia tools/webui/webui_template.html e si rigenera.\n#pragma once\n\nnamespace pvweb {\n"
            "static const char PAGE_APP[] = R\"PVAPP(" + page + ")PVAPP\";\n}  // namespace pvweb\n")
open(os.path.join(here, "app_page.html"), "w").write(page)          # copia per le prove
print("scritto %s (%d byte; %d parametri, %d sezioni, %d controlli; PROPHET-5: %d sezioni, %d controlli)" % (out, len(page), len(P), len(sum(layout["rows"], [])) + len(fx), sum(len(s["items"]) for s in sum(layout["rows"], []) + fx),
      len(sum(layout["p5"], [])), sum(len(s["items"]) for s in sum(layout["p5"], []))))
