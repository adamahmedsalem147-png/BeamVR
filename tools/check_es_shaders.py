"""Compile every headset shader variant with the NDK's glslc under OpenGL ES rules (multiview included)."""
import glob, os, re, subprocess, sys
from concurrent.futures import ThreadPoolExecutor
os.chdir(os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
glslc = sorted(glob.glob(os.path.join(os.environ["LOCALAPPDATA"], "Android/Sdk/ndk/*/shader-tools/windows-x86_64/glslc.exe")))[-1]
src = dict(re.findall(r'static const char\*(\w+)=R"\((.*?)\)";', open("src/shaders.h", encoding="utf8").read(), re.S))
base = [("VS_TERRAIN","FS_TERRAIN",""),("VS_SKY","FS_SKY",""),("VS_PROP","FS_PROP",""),("VS_PROP","FS_TREE",""),("VS_CAR","FS_CAR",""),("VS_CAR","FS_CAR","#define GLASS"),("VS_FX","FS_FX",""),("VS_PROP","FS_DEPTH","#define SHADOW"),("VS_PROP","FS_TREE","#define SHADOW"),("VS_CAR","FS_CAR","#define SHADOW")]
progs = [(v, f, d, m) for v, f, d in base for m in ((False,) if "SHADOW" in d else (True, False))]
# material ids come from the generated headers, as in Renderer::prog
def enum(path, name):
    body = re.search(r"enum\s+\w*\s*\{([^}]*\b" + name + r"\b[^}]*)\}", open(path, encoding="utf8").read()).group(1); v, out = -1, {}
    for e in body.split(","):
        k, _, x = e.strip().partition("="); v = int(x) if x.strip().isdigit() else v + 1; out[k.strip()] = v
    return out
M, P = enum("src/cars_gen.h", "NMAT"), enum("src/props_gen.h", "NMATALL")
DEFS = "\n#define NN 388\n" + "".join(f"#define {k} {v}\n" for k, v in {"NM": P["NMATALL"] * 2, "BLD": P["P_brick"], "LEAF0": P["P_pine"], "PANES": P["P_panes"], **{k: v for k, v in M.items() if k.startswith("M_")}}.items())
os.makedirs("build/es", exist_ok=True)
def run(job):
    i, name, stage, defs, mv = job
    # 310 es is the lowest version glslc accepts; the language rules used here match 300 es
    s = "#version 310 es\n" + ("#extension GL_OVR_multiview2:require\n" if mv else "") + "precision highp float;precision highp int;precision highp sampler2D;precision mediump sampler2DArray;precision mediump samplerCube;\n" + defs + DEFS
    if stage == "vert": s += "layout(num_views=2) in;\n#define VID gl_ViewID_OVR\n" if mv else "uniform int uView;\n#define VID uView\n"
    s += src["GLSL_COMMON"] + (src["GLSL_FRAG"] if stage == "frag" else "") + src[name]
    p = f"build/es/{i}_{name}.{stage}"; open(p, "w").write(s)
    r = subprocess.run([glslc, "--target-env=opengl", "-fauto-map-locations", "-fauto-bind-uniforms", p, "-o", p + ".spv"], capture_output=True, text=True)
    return p, r.returncode, r.stderr[-900:]
jobs = [(i, n, st, d, m) for i, (v, f, d, m) in enumerate(progs) for n, st in ((v, "vert"), (f, "frag"))]
with ThreadPoolExecutor(6) as ex: res = list(ex.map(run, jobs))
bad = [r for r in res if r[1]]
for p, _, e in bad: print("FAIL", p, "\n", e)
print(len(res) - len(bad), "of", len(res), "ok"); sys.exit(bool(bad))
