#!/usr/bin/env python3
"""The site's stage picture from the screens (docs/shots). The logo, the icons and the hub card: tools/make_logo.py."""
import os
from PIL import Image
os.chdir(os.path.join(os.path.dirname(__file__), '..'))
Image.open('docs/shots/stage-picture.png').convert('RGB').save('site/media/picture.jpg', quality=86)
print('site/media/picture.jpg')
