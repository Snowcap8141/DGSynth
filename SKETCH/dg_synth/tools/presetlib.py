# presetlib.py - conversione da valori fisici (Hz, secondi, ottave...) ai valori normalizzati 0..1 del synth.
# Legge la tabella dei parametri direttamente da pv_params.h: l'ordine e le curve sono sempre quelli veri.
import re, math

def load_params(path):
    s = open(path).read()
    enum = s[s.index("enum ParamId"):s.index("P_COUNT")]
    enum = re.sub(r"//[^\n]*", "", enum)                       # via i commenti (citano nomi di parametri)
    ids = re.findall(r"\bP_[A-Z0-9_]+", enum)
    ids = [i for i in ids if i != "P_COUNT"]
    a = s.index("static const ParamDef PARAMS[P_COUNT] = {")
    b = s.index("};", a)
    rows = []
    for m in re.finditer(r'\{"([^"]+)",\s*([^,]+),\s*([^,]+),\s*(C_\w+),\s*(\d+),\s*([^,]+),\s*(true|false)\s*\}', s[a:b]):
        ev = lambda t: eval(re.sub(r"(?<=[0-9.])f", "", t.strip()))
        rows.append(dict(name=m.group(1), mn=ev(m.group(2)), mx=ev(m.group(3)), curve=m.group(4), steps=int(m.group(5)),
                         dflt=ev(m.group(6)), detent=(m.group(7) == "true")))
    assert len(rows) == len(ids), (len(rows), len(ids))
    return ids, rows

def lin_inv(v, mn, mx, detent):
    n = (v - mn) / (mx - mn)
    n = min(1.0, max(0.0, n))
    if not detent:
        return n
    w = 0.03
    c = n - 0.5
    if abs(c) < 1e-9:
        return 0.5
    return 0.5 + math.copysign(abs(c) * (0.5 - w) / 0.5 + w, c)

def to_norm(row, v):
    c = row["curve"]
    if c == "C_STEP":
        return min(1.0, max(0.0, v / (row["steps"] - 1)))
    if c == "C_EXP":
        if v <= 0:
            return 0.0
        return min(1.0, max(0.0, math.log(v / row["mn"]) / math.log(row["mx"] / row["mn"])))
    if c == "C_QUAD":
        return min(1.0, max(0.0, math.sqrt(max(0.0, (v - row["mn"]) / (row["mx"] - row["mn"])))))
    return lin_inv(v, row["mn"], row["mx"], row["detent"])
