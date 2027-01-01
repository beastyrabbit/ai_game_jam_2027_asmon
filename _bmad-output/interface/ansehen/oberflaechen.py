# Verkleinert die Oberflächen der Modelle. Aufruf: uv run --no-project --with pillow python oberflaechen.py <Checkout> <Ordner mit T_Field_*.png>
import sys, os
from PIL import Image
Z = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'modelle'); Q, F = sys.argv[1:3]
for n, q in (('Spare', Q + '/art-source/export/spare/T_Spare_'), ('Field', F + '/T_Field_')):
    for t in ('D', 'N', 'ORM'):
        i = Image.open(f'{q}{t}.png').convert('RGB'); i = i.resize((1024, 1024) if t != 'ORM' else (512, 512), Image.LANCZOS); i.save(f'{Z}/{n}_{t}.webp', quality={'D': 82, 'N': 84, 'ORM': 78}[t], method=6)
