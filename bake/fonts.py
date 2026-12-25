# Cuts the four fixed weights out of the variable fonts. Run in this folder after:
#   npm install @fontsource-variable/sofia-sans @fontsource-variable/sofia-sans-extra-condensed
from fontTools.ttLib import TTFont
from fontTools.varLib.instancer import instantiateVariableFont
R='node_modules/@fontsource-variable/'
for pkg,w,out in [('sofia-sans-extra-condensed',700,'big'),('sofia-sans-extra-condensed',800,'huge'),('sofia-sans',500,'txt'),('sofia-sans',650,'bold')]:
    f=TTFont(R+f'{pkg}/files/{pkg}-latin-wght-normal.woff2'); f.flavor=None; instantiateVariableFont(f,{'wght':w},inplace=True); f.save(f'../assets/{out}.ttf')
    c=f.getBestCmap(); print(out,[hex(x) for x in (0xd7,0x2013,0x2019,0xb0,0x2039,0x203a) if x not in c], f['OS/2'].sCapHeight, f['head'].unitsPerEm)
