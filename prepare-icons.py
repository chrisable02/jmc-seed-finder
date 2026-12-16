from PIL import Image
from pathlib import Path
src = Image.open("structure-icons-new.png").convert("RGBA")
old = Image.open("structure-icons.png").convert("RGBA")
w,h = src.size
atlas = Image.new("RGBA",(19*96,96))
for i in range(19):
    cell = src.crop((round(i*w/19),round(h*.39),round((i+1)*w/19),round(h*.61)))
    if i == 17:
        cell = Image.open("trial-chamber-icon-new.png").convert("RGBA")
    bbox = cell.getchannel("A").point(lambda a:255 if a>100 else 0).getbbox()
    if bbox: cell = cell.crop(bbox)
    ratio = 90 / max(cell.size)
    cell = cell.resize((max(1,round(cell.width*ratio)),max(1,round(cell.height*ratio))),Image.Resampling.LANCZOS)
    atlas.alpha_composite(cell,(i*96+(96-cell.width)//2,(96-cell.height)//2))
atlas.save("dist/structure-icons.png")
compass=src.crop((round(17*w/19),round(h*.39),round(18*w/19),round(h*.61)))
bbox=compass.getchannel("A").point(lambda a:255 if a>100 else 0).getbbox()
if bbox: compass=compass.crop(bbox)
ratio = 90 / max(compass.size)
compass = compass.resize((max(1,round(compass.width*ratio)),max(1,round(compass.height*ratio))),Image.Resampling.LANCZOS)
out=Image.new("RGBA",(96,96))
out.alpha_composite(compass,((96-compass.width)//2,(96-compass.height)//2))
out.save("dist/spawn-icon.png")
