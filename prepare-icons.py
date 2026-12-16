from PIL import Image
from pathlib import Path
src = Image.open("structure-icons-new.png").convert("RGBA")
old = Image.open("structure-icons.png").convert("RGBA")
w,h = src.size
atlas = Image.new("RGBA",(19*96,96))
for i in range(19):
    cell = src.crop((round(i*w/19),round(h*.39),round((i+1)*w/19),round(h*.61)))
    if i == 17:
        # The new artwork has a compass here; retain the trial chamber icon.
        cell = old.crop((round(i*old.width/19),0,round((i+1)*old.width/19),old.height))
    bbox = cell.getchannel("A").point(lambda a:255 if a>100 else 0).getbbox()
    if bbox: cell = cell.crop(bbox)
    cell.thumbnail((90,90),Image.Resampling.LANCZOS)
    atlas.alpha_composite(cell,(i*96+(96-cell.width)//2,(96-cell.height)//2))
atlas.save("dist/structure-icons.png")
compass=src.crop((round(17*w/19),round(h*.39),round(18*w/19),round(h*.61)))
bbox=compass.getchannel("A").point(lambda a:255 if a>100 else 0).getbbox()
if bbox: compass=compass.crop(bbox)
compass.thumbnail((90,90),Image.Resampling.LANCZOS)
out=Image.new("RGBA",(96,96))
out.alpha_composite(compass,((96-compass.width)//2,(96-compass.height)//2))
out.save("dist/spawn-icon.png")
