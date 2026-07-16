# -*- coding: utf-8 -*-
"""把 export_png/slide_*.png 嵌入 16:9 PPTX，每页满幅铺图，忠实还原磨砂玻璃网页。"""
import os
from pptx import Presentation
from pptx.util import Emu

HERE = os.path.dirname(os.path.abspath(__file__))
PNG_DIR = os.path.join(HERE, "export_png")
OUT = os.path.join(HERE, "Git智能客户端_项目演示.pptx")

# 16:9 幻灯片尺寸（EMU：1 inch = 914400），13.333in x 7.5in
SLIDE_W = Emu(12192000)
SLIDE_H = Emu(6858000)

prs = Presentation()
prs.slide_width = SLIDE_W
prs.slide_height = SLIDE_H
blank = prs.slide_layouts[6]  # 空白版式

n = 1
while True:
    png = os.path.join(PNG_DIR, "slide_%d.png" % n)
    if not os.path.exists(png):
        break
    slide = prs.slides.add_slide(blank)
    slide.shapes.add_picture(png, 0, 0, width=SLIDE_W, height=SLIDE_H)
    n += 1

prs.save(OUT)
print("wrote %s with %d slides" % (OUT, n - 1))
