"""Run on macOS: uv run --with pillow --with resvg-py python assets/generate.py"""
from io import BytesIO
from pathlib import Path
from subprocess import run
from tempfile import TemporaryDirectory
from PIL import Image
from resvg_py import svg_to_bytes

assets = Path(__file__).resolve().parent
mark = (assets/'mark.svg').read_text().strip()
client = assets.parent/'client/gliff-mac'
source = client.read_text()
begin = source.index("ICON = '''") + len("ICON = '''")
end = source.index("'''", begin)
client.write_text(source[:begin] + mark + '\n' + source[end:])

# Optical padding matches macOS app icons. Linux uses the full SVG canvas.
tile = Image.open(BytesIO(svg_to_bytes(svg_string=mark, width=1648, height=1648)))
canvas = Image.new('RGBA', (2048, 2048))
canvas.alpha_composite(tile, (200, 200))
with TemporaryDirectory() as tmp:
    folder = Path(tmp)/'GliffMac.iconset'
    folder.mkdir()
    for n in (16, 32, 128, 256, 512):
        for scale in (1, 2):
            px = n * scale
            image = canvas.resize((px, px), Image.Resampling.LANCZOS)
            image.save(folder/f"icon_{n}x{n}{'@2x' if scale == 2 else ''}.png")
            if px == 1024:
                image.save(assets/'GliffMac.png')
    run(['iconutil','-c','icns',folder,'-o',assets/'GliffMac.icns'], check=True)
    check = Path(tmp)/'check.iconset'
    run(['iconutil','-c','iconset',assets/'GliffMac.icns','-o',check], check=True)
    assert all(Image.open(check/f.name).size == Image.open(f).size for f in folder.glob('*.png'))

# Render the compact transparent lockup on Mac and embed it in the standalone GTK client.
svg=(assets/'wordmark.svg').read_text().replace('<rect width="100%" height="100%" fill="#0e0e0e"/>','')
svg=svg.replace('0 0 555 126','48 22 458 86').replace('width="1665"','width="1374"').replace('height="378"','height="258"')
(assets/'melt.png').write_bytes(svg_to_bytes(svg_string=svg))
manager=assets.parent/'client/gliff-manager'
text=manager.read_text()
marker="WORDMARK = b" + "'"*3
start=text.index(marker)+len(marker)
manager.write_text(text[:start]+svg+text[text.index("'"*3,start):])
