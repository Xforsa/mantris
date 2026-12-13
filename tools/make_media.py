#!/usr/bin/env python3
"""The site's pictures and the hub card from the logo (firmware/mantris/icon.png) and the screens (docs/shots)."""
import os
from PIL import Image
os.chdir(os.path.join(os.path.dirname(__file__), '..'))
logo = Image.open('firmware/mantris/icon.png').convert('RGB')
cat = logo.crop((36, 30, 606, 540))                      # the cat in its ring and the mantis next to it
sq = Image.new('RGB', (570, 570), logo.getpixel((4, 4))); sq.paste(cat, (0, 40)); cat = sq
cat.resize((512, 512), Image.LANCZOS).save('docs/card.png', optimize=True)
cat.resize((180, 180), Image.LANCZOS).save('site/media/icon-180.png', optimize=True)
cat.resize((32, 32), Image.LANCZOS).save('site/media/icon-32.png', optimize=True)
logo.save('site/media/logo.png', optimize=True)
Image.open('docs/shots/stage-picture.png').convert('RGB').save('site/media/picture.jpg', quality=86)
print('docs/card.png', os.path.getsize('docs/card.png'))
