"""
generar_reporte.py — convierte los LEEME.md de cada carpeta a LaTeX (secciones/*.tex)
para que reporte_estadias.tex los incluya. Correr cada vez que cambie un LEEME:

  python generar_reporte.py          -> genera secciones/
  python generar_reporte.py --pdf    -> además compila el PDF con pdflatex (MiKTeX)

Soporta lo que usan los LEEME: títulos, párrafos, listas, tablas, bloques de código,
**negritas**, `código` e imágenes ![pie](ruta).
"""
import pathlib
import re
import subprocess
import sys

sys.stdout.reconfigure(encoding="utf-8", errors="replace")

AQUI = pathlib.Path(__file__).resolve().parent
RAIZ = AQUI.parent
SECC = AQUI / "secciones"

# (archivo .md, nombre de la sección .tex) en el orden del reporte
FUENTES = [
    ("LEEME.md", "00_proyecto"),
    ("03_diseno_3D/LEEME.md", "01_mecanica"),
    ("01_firmware_ESP32/LEEME.md", "02_firmware"),
    ("01_firmware_ESP32/sitl/LEEME.md", "03_sitl"),
    ("05_codigo_fuente_y_pruebas/LEEME.md", "04_pagina"),
    ("02_pagina_web/LEEME.md", "05_demo"),
    ("06_versiones_anteriores/LEEME.md", "06_versiones"),
    ("04_instructivo_SolidWorks_figuras/LEEME.md", "07_solidworks"),
    ("PROGRESO.md", "08_progreso"),
]

SIMBOLOS = {
    "✅": "Hecho", "⏳": "Pendiente", "❌": "No aplica", "←": r"$\leftarrow$", "→": r"$\rightarrow$",
    "²": r"$^2$", "·": r"$\cdot$", "−": "-", "–": "--", "—": "---", "Ω": r"$\Omega$", "µ": r"$\mu$",
    "±": r"$\pm$", "≈": r"$\approx$", "≤": r"$\leq$", "≥": r"$\geq$", "×": r"$\times$", "Δ": r"$\Delta$", "ω": r"$\omega$", "\u00a0": "~",
}


def esc(t):
    t = t.replace("\\", "\x00")
    for a, b in (("&", r"\&"), ("%", r"\%"), ("$", r"\$"), ("#", r"\#"), ("_", r"\_"),
                 ("{", r"\{"), ("}", r"\}"), ("~", r"\textasciitilde{}"), ("^", r"\textasciicircum{}")):
        t = t.replace(a, b)
    t = t.replace("\x00", r"\textbackslash{}")
    for a, b in SIMBOLOS.items():
        t = t.replace(a, b)
    return t


def en_linea(t, base):
    """Texto con `código`, **negritas** e imágenes."""
    partes = re.split(r"(`[^`]+`)", t)
    out = []
    for p in partes:
        if p.startswith("`") and p.endswith("`") and len(p) > 1:
            out.append(r"\texttt{" + esc(p[1:-1]).replace("/", r"/\allowbreak{}").replace("|", r"|\allowbreak{}") + "}")
            continue
        img = re.fullmatch(r"\s*!\[(.*?)\]\((.*?)\)\s*", p)
        if img:
            ruta = (base / img.group(2)).resolve().relative_to(RAIZ).as_posix()
            out.append("\\begin{figure}[H]\\centering\\includegraphics[width=0.8\\linewidth]{../" + ruta +
                       "}\\caption{" + esc(img.group(1)) + "}\\end{figure}")
            continue
        p = esc(p)
        p = re.sub(r"\*\*(.+?)\*\*", r"\\textbf{\1}", p)
        p = re.sub(r"(?<![\w*])\*(?!\s)(.+?)(?<!\s)\*(?!\w)", r"\\emph{\1}", p)
        out.append(p)
    return "".join(out)


def celdas(fila):
    fila = fila.strip().strip("|")
    return [c.strip().replace("\\|", "|") for c in re.split(r"(?<!\\)\|", fila)]


def convertir(md, base, nivel_base):
    niveles = ["section", "subsection", "subsubsection", "paragraph"]
    md = re.sub(r"<!-- equipo -->.*?<!-- /equipo -->\n?", "", md, flags=re.S)
    lineas = md.splitlines()
    out, i, lista = [], 0, None

    def cerrar_lista():
        nonlocal lista
        if lista:
            out.append(f"\\end{{{lista}}}")
            lista = None

    while i < len(lineas):
        l = lineas[i]
        if l.startswith("```"):
            cerrar_lista()
            i += 1
            bloque = []
            while i < len(lineas) and not lineas[i].startswith("```"):
                bloque.append(lineas[i])
                i += 1
            codigo = "\n".join(bloque)
            for a, b in (("←", "<-"), ("→", "->"), ("·", "*"), ("µ", "u"), ("—", "--"), ("–", "-")):
                codigo = codigo.replace(a, b)   # listings solo acepta acentos (ver literate)
            out.append("\\begin{lstlisting}\n" + codigo + "\n\\end{lstlisting}")
        elif m := re.match(r"(#+)\s+(.*)", l):
            cerrar_lista()
            n = min(len(m.group(1)) - 1 + nivel_base, 3)
            out.append(f"\\{niveles[n]}{{{en_linea(m.group(2), base)}}}")
        elif l.lstrip().startswith("|"):
            cerrar_lista()
            filas = []
            while i < len(lineas) and lineas[i].lstrip().startswith("|"):
                if not re.fullmatch(r"\s*\|[\s:|-]+\|\s*", lineas[i]):
                    filas.append(celdas(lineas[i]))
                i += 1
            i -= 1
            nc = max(len(f) for f in filas)
            out.append("\\begin{center}\\small\\begin{tabularx}{\\linewidth}{" + "|X" * nc + "|}\\hline")
            for k, f in enumerate(filas):
                f += [""] * (nc - len(f))
                txt = " & ".join(en_linea(c, base) for c in f)
                out.append((r"\rowcolor{gray!15}" if k == 0 else "") + txt + r" \\ \hline")
            out.append("\\end{tabularx}\\end{center}")
        elif m := re.match(r"\s*(-|\d+\.)\s+(.*)", l):
            tipo = "itemize" if m.group(1) == "-" else "enumerate"
            if lista != tipo:
                cerrar_lista()
                out.append(f"\\begin{{{tipo}}}")
                lista = tipo
            out.append("\\item " + en_linea(m.group(2), base))
        elif not l.strip():
            cerrar_lista()
            out.append("")
        else:
            if lista:   # continuación de un elemento
                out[-1] += " " + en_linea(l.strip(), base)
            else:
                out.append(en_linea(l, base) + ("\\\\" if l.endswith("  ") else ""))
        i += 1
    cerrar_lista()
    return "\n".join(out) + "\n"


SECC.mkdir(exist_ok=True)
for md, nombre in FUENTES:
    ruta = RAIZ / md
    if not ruta.exists():
        print("falta", md)
        continue
    tex = f"% GENERADO desde {md} por generar_reporte.py. Edita el .md, no este archivo.\n"
    tex += convertir(ruta.read_text(encoding="utf-8"), ruta.parent, 0)
    (SECC / f"{nombre}.tex").write_text(tex, encoding="utf-8")
    print("ok", md, "->", f"secciones/{nombre}.tex")

# Anexo: los LEEME de las demás carpetas, un nivel de título más abajo
usados = {(RAIZ / md).resolve() for md, _ in FUENTES}
anexo = ("% GENERADO por generar_reporte.py desde los LEEME de las subcarpetas.\n"
         "\\section{Anexo: contenido de las carpetas}\n")
for ruta in sorted(RAIZ.rglob("LEEME.md"), key=lambda r: r.parent.as_posix().lower()):
    if ruta.resolve() in usados or any(p in ("build", "build_wokwi") for p in ruta.parts):
        continue
    rel = ruta.parent.relative_to(RAIZ).as_posix()
    md = re.sub(r"^# (.*)$", lambda m: f"# {m.group(1)} (`{rel}/`)", ruta.read_text(encoding="utf-8"), count=1, flags=re.M)
    anexo += convertir(md, ruta.parent, 1)
(SECC / "09_anexo_carpetas.tex").write_text(anexo, encoding="utf-8")
print("ok anexo -> secciones/09_anexo_carpetas.tex")

if "--pdf" in sys.argv:
    for _ in range(2):   # dos pasadas para el índice
        r = subprocess.run(["pdflatex", "-interaction=nonstopmode", "-halt-on-error", "reporte_estadias.tex"],
                           cwd=AQUI, capture_output=True, text=True, encoding="utf-8", errors="replace")
        if r.returncode:
            print(r.stdout[-3000:])
            sys.exit("pdflatex falló")
    print("PDF: reporte/reporte_estadias.pdf")
