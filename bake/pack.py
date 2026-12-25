# Turns the ray-traced pictures into the files the program includes.
from PIL import Image; import json, os, sys, numpy as np
HERE=os.path.dirname(os.path.abspath(__file__)); O=HERE+'/out/'; A=HERE+'/../assets/'
rng=np.random.default_rng(1)
for n in ['front','left','right','up','down','back']:
    if os.path.exists(O+n+'.png'): Image.open(O+n+'.png').convert('RGB').save(A+n+'.jpg',quality=93,subsampling=0)
    elif not os.path.exists(A+n+'.jpg'): Image.new('RGB',(512,512),{'front':(50,30,30),'left':(30,50,30),'right':(30,30,50),'up':(20,30,40),'down':(50,50,50),'back':(40,40,20)}[n]).save(A+n+'.jpg')
g=json.load(open(O+'gun.json')); fr=[Image.open(O+f'gun{i}.png').convert('RGBA') for i in range(6) if os.path.exists(O+f'gun{i}.png')]
w,h=fr[0].size; W=Image.new('RGBA',(w*3,h*2))
for i in range(6): W.paste(fr[min(i,len(fr)-1)],((i%3)*w,(i//3)*h))
W.save(A+'gun.png')
K=[0,1,.72,.48,.28,.12]; m=g['frames'][0]
open(HERE+'/../src/gun.h','w').write(f"""// Written by bake/pack.py: where the weapon sits on a 16:9 screen, in fractions from the bottom left.
#pragma once
constexpr float GUN_X0 = {g['x0']}f, GUN_X1 = {g['x1']:.4f}f, GUN_Y1 = {g['y1']}f, GUN_MX = {m[0]:.4f}f, GUN_MY = {m[1]:.4f}f, RANGE_PAD = {1+16/3072:.6f}f;
constexpr int GUN_FRAMES = 6; constexpr float GUN_KICK[6] = {{0.f, 1.f, .72f, .48f, .28f, .12f}};
""")
