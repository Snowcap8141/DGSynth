#!/usr/bin/env python3
# gen_font_tiny.py - genera ../pv_font_tiny.h: il carattere piccolo (celle da 5x9 pixel) per le scritte fitte del pannello PROPHET-5.
# Ogni lettera e' disegnata grande con un font di Windows (Arial Narrow grassetto, se manca Consolas grassetto), centrata nella cella e
# rimpicciolita: i valori sono l'opacita' 0..255 di ogni pixel, nello stesso formato di pv_font.h (PvFont: larghezza, altezza, dati).
# Uso:  python gen_font_tiny.py <file di uscita pv_font_tiny.h> [percorso del font .ttf]
import sys, os
from PIL import Image, ImageDraw, ImageFont

W, H, SS = 5, 9, 8                     # cella e sovracampionamento
CAP = 6.6                              # altezza delle maiuscole in pixel
HAND = {"M": ["#...#", "##.##", "#.#.#", "#.#.#", "#...#", "#...#", "#...#"],
        "W": ["#...#", "#...#", "#...#", "#.#.#", "#.#.#", "##.##", "#...#"]}

def pick_font(arg):
    if arg: return arg
    win = os.environ.get("WINDIR", "C:\\Windows")
    for n in ("ARIALNB.TTF", "consolab.ttf"):
        p = os.path.join(win, "Fonts", n)
        if os.path.exists(p): return p
    raise SystemExit("font non trovato: passarne uno come secondo argomento")

def main():
    out = sys.argv[1]
    path = pick_font(sys.argv[2] if len(sys.argv) > 2 else None)
    # dimensione del font tale che la "H" sia alta CAP pixel
    size = 10
    for _ in range(40):
        f = ImageFont.truetype(path, size * SS)
        b = f.getbbox("H")
        h = (b[3] - b[1]) / SS
        size *= CAP / h
    f = ImageFont.truetype(path, int(round(size * SS)))
    hb = f.getbbox("H")
    rows = []
    for ch in range(32, 127):
        img = Image.new("L", (W * SS, H * SS), 0)
        d = ImageDraw.Draw(img)
        bb = d.textbbox((0, 0), chr(ch), font=f)
        gw = bb[2] - bb[0]
        x = (W * SS - gw) // 2 - bb[0]
        y = int(1 * SS) - hb[1]                       # la riga alta delle maiuscole a 1 pixel dal bordo
        if gw > W * SS:                               # lettera piu' larga della cella: si stringe
            tmp = Image.new("L", (gw + SS, H * SS), 0)
            ImageDraw.Draw(tmp).text((-bb[0], y), chr(ch), font=f, fill=255)
            img = tmp.resize((W * SS, H * SS), Image.LANCZOS)
        else:
            d.text((x, y), chr(ch), font=f, fill=255)
        small = img.resize((W, H), Image.BOX)
        px = list(small.tobytes())
        px = [min(255, int(v * 1.35)) for v in px]    # un po' piu' pieno: a questa misura il grigio si legge male
        if chr(ch) in HAND:                           # a 5 pixel la M e la W rimpicciolite si confondono (M sembra N): disegnate a mano
            px = [0] * (W * H)
            for r, bits in enumerate(HAND[chr(ch)]):
                for c in range(5):
                    if bits[c] == "#": px[(r + 1) * W + c] = 255
        rows.append((ch, px))
    with open(out, "w", newline="\n") as o:
        o.write("// pv_font_tiny.h - carattere piccolo (celle %dx%d) per le scritte fitte del pannello PROPHET-5.\n" % (W, H))
        o.write("// GENERATO da tools/gen_font_tiny.py (da %s). Stesso formato di pv_font.h.\n" % os.path.basename(path))
        o.write("#pragma once\n#include \"pv_font.h\"\n\nstatic const uint8_t pv_font_tiny_data[] = {\n")
        for ch, px in rows:
            name = chr(ch).replace("\\", "\\\\").replace("'", "\\'")
            o.write("  " + ",".join(str(v) for v in px) + ",  // '%s'\n" % name)
        o.write("};\nstatic const PvFont pv_font_tiny = { %d, %d, pv_font_tiny_data };\n" % (W, H))
    print("scritto", out, "da", path)

if __name__ == "__main__":
    main()
