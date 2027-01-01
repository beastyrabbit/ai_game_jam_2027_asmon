import sys
from pathlib import Path

here = Path(__file__).resolve().parent
sys.path.insert(0, str(here))
import workshop as w, folk, blkit as bk

args = sys.argv[sys.argv.index("--") + 1 :]
name = args[0]
out = Path(args[1]).resolve()
out.mkdir(parents=True, exist_ok=True)
stock = out.parent / "stock"
stock.mkdir(exist_ok=True)
scene = bk.reset()
slim = name == "Shooter"
probe = "probe" in args
folk.upper(slim)
if not probe:
    folk.body(slim)
obj = w.mesh(name, stock)
print("SOURCE", bk.tris(obj), flush=True)
from studio import show

if probe:
    show(out, "probe", (16, 10, 120), 124, wide=True)

else:
    import gesture as g, contact

    sk = g.rig()
    survey = contact.Survey(obj)
    counts = g.clips(slim)
    seq = {
        k: [g.frame(k, i, slim, survey.source) for i in range(n + 1)]
        for k, n in counts.items()
    }
    if "survey" in args:
        survey.sample(seq)
    elif "quick" in args:
        show(out, "full", (0, 6, 82), 184)
    else:
        from publish import export

        export(name, out, sk, obj, seq)
