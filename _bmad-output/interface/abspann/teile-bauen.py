# Bilder der echten 3D-Welt für Ende und Abspann. Quelle: Prüfbilder aus Blender auf jam/welt und jam/pflanzen, keine Aufnahmen aus Unreal.
# Aufruf: uv run --no-project --with pillow python teile-bauen.py <Checkout jam/welt> <Checkout jam/pflanzen>
import os, sys
from PIL import Image
Z = os.path.dirname(os.path.abspath(__file__)) + '/teile/'; W, P = sys.argv[1] + '/_bmad-output/welt-modelle/pruefbilder/', sys.argv[2] + '/_bmad-output/pflanzen/bilder/'
for q, z in ((P + 'Wahrzeichen-Dach', 'dach'), (W + 'hoch-ankunft', 'ankunft'), (W + 'hoch-nordtor', 'tor'), (W + 'hoch-ruine', 'ruine'), (W + 'hoch-porter', 'porter'), (W + 'nah-hoehle', 'nest'), (W + 'hoch-quartier', 'posten')): Image.open(q + '.webp').convert('RGB').resize((1920, 1080), Image.LANCZOS).save(Z + z + '.jpg', quality=84)
