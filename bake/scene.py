# Ray-traces everything in the range that never moves, seen from the shooter's eye.
# usage: python scene.py faces|weapon|look [quality]
import bpy, bmesh, json, math, sys, os
from mathutils import Vector, Matrix, Euler
HERE=os.path.dirname(os.path.abspath(__file__)); A=HERE+'/../assets/'; O=HERE+'/out/'; os.makedirs(O,exist_ok=True)
mode=sys.argv[1]; Q=float(sys.argv[2]) if len(sys.argv)>2 else 1
bpy.ops.wm.read_factory_settings(use_empty=True)
S=bpy.context.scene; S.render.engine='CYCLES'; C=S.cycles
C.device='CPU'; C.use_denoising=True; C.denoiser='OPENIMAGEDENOISE'; C.max_bounces=5; C.diffuse_bounces=3; C.glossy_bounces=3; C.transparent_max_bounces=4
C.caustics_reflective=False; C.caustics_refractive=False; C.sample_clamp_indirect=4; C.use_adaptive_sampling=True; C.adaptive_threshold=.02; C.blur_glossy=.5
S.view_settings.view_transform='AgX'; S.view_settings.look='AgX - Punchy'; S.view_settings.exposure=1.0
S.render.image_settings.file_format='PNG'; S.render.image_settings.color_depth='16'; S.render.use_persistent_data=True; S.render.dither_intensity=1
B=Matrix(((1,0,0),(0,0,-1),(0,1,0)))            # y-up game space to z-up Blender
def lin(h): 
    c=[int(h[i:i+2],16)/255 for i in (1,3,5)]; return [x/12.92 if x<=.04045 else ((x+.055)/1.055)**2.4 for x in c]
img=lambda n,cs='sRGB':(lambda i:(setattr(i.colorspace_settings,'name',cs),i)[1])(bpy.data.images.load(A+n))
MAP,NRM,RGH,PAINT=img('c_map.png'),img('c_nrm.png','Non-Color'),img('c_rgh.png','Non-Color'),img('paint.png','Non-Color')

def mat(name,build):
    m=bpy.data.materials.new(name); m.use_nodes=True; t=m.node_tree; t.nodes.clear(); out=t.nodes.new('ShaderNodeOutputMaterial'); p=t.nodes.new('ShaderNodeBsdfPrincipled'); t.links.new(p.outputs[0],out.inputs[0]); build(t,p,out); return m
def N(t,k,**kw):
    n=t.nodes.new(k)
    for a,v in kw.items(): setattr(n,a,v)
    return n
def tex(t,im,scale,noncol=False,off=(0,0,0)):
    g=N(t,'ShaderNodeNewGeometry'); mp=N(t,'ShaderNodeMapping'); mp.inputs['Scale'].default_value=(1/scale,)*3; mp.inputs['Location'].default_value=off
    n=N(t,'ShaderNodeTexImage',image=im,projection='BOX',projection_blend=.15); t.links.new(g.outputs['Position'],mp.inputs[0]); t.links.new(mp.outputs[0],n.inputs[0]); return n
def mul(t,a,b,f=1):
    m=N(t,'ShaderNodeMix',data_type='RGBA',blend_type='MULTIPLY'); m.inputs[0].default_value=f; t.links.new(a,m.inputs[6]); t.links.new(b,m.inputs[7]); return m.outputs[2]
def math_(t,op,a,b=None,c=None):
    m=N(t,'ShaderNodeMath',operation=op)
    for i,v in enumerate((a,b,c)):
        if v is None: continue
        if isinstance(v,(int,float)): m.inputs[i].default_value=v
        else: t.links.new(v,m.inputs[i])
    return m.outputs[0]
def vcol(t): return N(t,'ShaderNodeVertexColor',layer_name='col').outputs[0]
def rgbmul(t,c,k):
    m=N(t,'ShaderNodeMix',data_type='RGBA',blend_type='MULTIPLY'); m.inputs[0].default_value=1; t.links.new(c,m.inputs[6]); m.inputs[7].default_value=(k[0],k[1],k[2],1); return m.outputs[2]

def concrete(t,p,out):
    a=tex(t,MAP,3.1); big=N(t,'ShaderNodeTexNoise'); big.inputs['Scale'].default_value=.55; big.inputs['Detail'].default_value=6
    g=N(t,'ShaderNodeNewGeometry'); t.links.new(g.outputs['Position'],big.inputs['Vector'])
    r=N(t,'ShaderNodeValToRGB'); r.color_ramp.elements[0].position=.32; r.color_ramp.elements[0].color=(.5,.5,.52,1); r.color_ramp.elements[1].position=.66; t.links.new(big.outputs[0],r.inputs[0])
    c=mul(t,mul(t,a.outputs[0],vcol(t)),r.outputs[0]); t.links.new(rgbmul(t,c,(.95,.96,1)),p.inputs['Base Color']); p.inputs['Roughness'].default_value=.88
    b=N(t,'ShaderNodeBump'); b.inputs['Strength'].default_value=.45; b.inputs['Distance'].default_value=.02; t.links.new(a.outputs[0],b.inputs['Height']); t.links.new(b.outputs[0],p.inputs['Normal'])
def floor(t,p,out):
    a=tex(t,MAP,4); h=tex(t,MAP,1.3); g=N(t,'ShaderNodeNewGeometry'); s=N(t,'ShaderNodeSeparateXYZ'); t.links.new(g.outputs['Position'],s.inputs[0])
    cb=N(t,'ShaderNodeCombineXYZ'); t.links.new(math_(t,'MULTIPLY_ADD',s.outputs[0],1/16,.5),cb.inputs[0]); t.links.new(math_(t,'MULTIPLY_ADD',s.outputs[1],-1/33,1-3/33),cb.inputs[1])
    pn=N(t,'ShaderNodeTexImage',image=PAINT,extension='CLIP'); t.links.new(cb.outputs[0],pn.inputs[0])
    n=N(t,'ShaderNodeTexNoise'); n.inputs['Scale'].default_value=.42; n.inputs['Detail'].default_value=5; n.inputs['Roughness'].default_value=.55; t.links.new(g.outputs['Position'],n.inputs['Vector'])
    wet=N(t,'ShaderNodeMapRange'); wet.inputs[1].default_value=.44; wet.inputs[2].default_value=.62; t.links.new(n.outputs[0],wet.inputs[0])
    base=rgbmul(t,a.outputs[0],(.34,.35,.38)); dark=rgbmul(t,a.outputs[0],(.13,.14,.155))
    m=N(t,'ShaderNodeMix',data_type='RGBA'); t.links.new(wet.outputs[0],m.inputs[0]); t.links.new(base,m.inputs[6]); t.links.new(dark,m.inputs[7])
    m2=N(t,'ShaderNodeMix',data_type='RGBA'); t.links.new(pn.outputs[0],m2.inputs[0]); t.links.new(m.outputs[2],m2.inputs[6]); m2.inputs[7].default_value=(.62,.63,.62,1); t.links.new(m2.outputs[2],p.inputs['Base Color'])
    rr=N(t,'ShaderNodeMapRange'); rr.inputs[3].default_value=.62; rr.inputs[4].default_value=.05; t.links.new(wet.outputs[0],rr.inputs[0]); t.links.new(math_(t,'ADD',rr.outputs[0],math_(t,'MULTIPLY_ADD',h.outputs[0],-.22,.1)),p.inputs['Roughness'])
    b=N(t,'ShaderNodeBump'); b.inputs['Distance'].default_value=.012; t.links.new(math_(t,'MULTIPLY_ADD',wet.outputs[0],-.36,.42),b.inputs['Strength']); t.links.new(h.outputs[0],b.inputs['Height']); t.links.new(b.outputs[0],p.inputs['Normal'])
def metal(t,p,out):
    n=tex(t,MAP,.8); t.links.new(mul(t,vcol(t),n.outputs[0],.5),p.inputs['Base Color']); p.inputs['Metallic'].default_value=.35
    t.links.new(math_(t,'MULTIPLY_ADD',n.outputs[0],.5,.2),p.inputs['Roughness'])
def foam(t,p,out): t.links.new(vcol(t),p.inputs['Base Color']); p.inputs['Roughness'].default_value=.95
def emit(col,st): 
    def f(t,p,out): p.inputs['Base Color'].default_value=(0,0,0,1); p.inputs['Emission Color'].default_value=(*col,1); p.inputs['Emission Strength'].default_value=st
    return f
M={'wall':mat('wall',concrete),'floor':mat('floor',floor),'metal':mat('metal',metal),'foam':mat('foam',foam),'lights':mat('lights',emit((.84,.93,1),85)),'warm':mat('warm',emit((1,.42,.13),190)),'red':mat('red',emit((1,.05,.03),14))}

def make(key,recs,bevel):
    bm=bmesh.new(); col=bm.loops.layers.color.new('col')
    for r in recs:
        if r[0]=='b':
            _,w,h,d,x,y,z,c,rot=r; k=bmesh.ops.create_cube(bm,size=1); vs=k['verts']; R=B@Euler(rot,'XYZ').to_matrix()
            T=Matrix.Translation(B@Vector((x,y,z)))@R.to_4x4()@Matrix.Diagonal((w,h,d,1))
            fs=list({f for v in vs for f in v.link_faces}); bmesh.ops.transform(bm,matrix=T,verts=vs)
            m=min(w,h,d)
            if bevel and m>.024:
                bw=min(bevel,m*.2); es=list({e for v in vs for e in v.link_edges}); q=bmesh.ops.bevel(bm,geom=es,offset=bw,segments=2,affect='EDGES',profile=.6); fs=list(set(q['faces'])|{f for v in q['verts'] for f in v.link_faces})
        else:
            _,rad,ln,x,y,z,c,ax=r; k=bmesh.ops.create_cone(bm,cap_ends=True,segments=14,radius1=rad,radius2=rad,depth=ln); vs=k['verts']   # along blender z
            R={'z':Euler((math.pi/2,0,0)),'x':Euler((0,math.pi/2,0)),'y':Euler((0,0,0))}[ax].to_matrix(); bmesh.ops.transform(bm,matrix=Matrix.Translation(B@Vector((x,y,z)))@R.to_4x4(),verts=vs); fs=list({f for v in vs for f in v.link_faces})
        L=lin(c); L=[min(1,v*{'foam':3.2,'metal':1.8}.get(key,1)) for v in L]
        for f in fs:
            for l in f.loops: l[col]=(*L,1)
    me=bpy.data.meshes.new(key); bm.to_mesh(me); bm.free(); me.materials.append(M[key]); o=bpy.data.objects.new(key,me); S.collection.objects.link(o); return o
geo=json.load(open(A+'geo.json'))
W,F,Bk,H=8,3,-30,4.6
wall,mt=geo['wall'],geo['metal']
wall+= [['b',17.4,5.2,.4,0,2.6,F+1.3,'#9da1a4',[0,0,0]],['b',.5,H,1.6,-8.25,2.3,F+.6,'#b9bcbf',[0,0,0]],['b',.5,H,1.6,8.25,2.3,F+.6,'#b9bcbf',[0,0,0]]]
mt+= [['b',1.7,2.5,.1,0,1.25,F+1.08,'#2c3236',[0,0,0]],['b',.03,2.4,.12,0,1.22,F+1.05,'#0c0e0f',[0,0,0]]]
warm=[]; red=[]
for s in (-1,1):
    for z in (-2,-10,-18,-26):          # warm bulkhead lamps on every second pillar
        warm.append(['b',.05,.22,.12,s*7.36,3.35,z,'#ffffff',[0,0,0]]); mt.append(['b',.1,.3,.2,s*7.42,3.35,z,'#1a1d1f',[0,0,0]]); mt.append(['b',.16,.025,.22,s*7.36,3.51,z,'#1a1d1f',[0,0,0]])
for x in (-6,-2,2,6): red.append(['b',.05,.05,.03,x,4.78,Bk+.24,'#ffffff',[0,0,0]])
make('floor',[['b',16.6,.4,34.6,0,-.2,-12.7,'#ffffff',[0,0,0]]],0); make('wall',wall,.02); make('metal',mt,.006); make('foam',geo['foam'],.012); make('lights',geo['lights'],0); make('warm',warm,0); make('red',red,0)

w=bpy.data.worlds.new('w'); S.world=w; w.use_nodes=True; t=w.node_tree; bg=t.nodes['Background']; e=N(t,'ShaderNodeTexEnvironment',image=img('sky.jpg')); mp=N(t,'ShaderNodeMapping'); mp.inputs['Rotation'].default_value=(0,0,.55); tc=N(t,'ShaderNodeTexCoord')
t.links.new(tc.outputs['Generated'],mp.inputs[0]); t.links.new(mp.outputs[0],e.inputs[0]); t.links.new(e.outputs[0],bg.inputs[0]); bg.inputs[1].default_value=1.25
sun=bpy.data.lights.new('moon','SUN'); sun.energy=.9; sun.angle=.03; sun.color=(.6,.76,1); so=bpy.data.objects.new('moon',sun); so.rotation_euler=Vector((-10,12,-17)).to_track_quat('-Z','Y').to_euler(); so.rotation_euler=(B@Vector((10,-17,-16))).to_track_quat('-Z','Y').to_euler(); S.collection.objects.link(so)

cam=bpy.data.cameras.new('c'); co=bpy.data.objects.new('c',cam); S.collection.objects.link(co); S.camera=co; co.location=(0,0,1.65); cam.clip_start=.02; cam.sensor_fit='HORIZONTAL'
def look(d,up): 
    z=-Vector(d).normalized(); x=Vector(up).cross(z).normalized(); y=z.cross(x); co.matrix_world=Matrix.Translation((0,0,1.65))@Matrix((x,y,z)).transposed().to_4x4()
def shot(path,w_,h_,spp): S.render.resolution_x=int(w_); S.render.resolution_y=int(h_); S.render.resolution_percentage=100; C.samples=int(spp); S.render.filepath=path; bpy.ops.render.render(write_still=True)

if mode=='look':
    look((0,1,-.02),(0,0,1)); cam.angle=math.radians(103); shot(O+'look.png',1280*Q,720*Q,40)
if mode=='faces':
    PAD=1+16/3072                      # a hair of overscan, so seams between faces can filter
    cam.angle=2*math.atan(PAD)
    faces=[('front',(0,1,0),(0,0,1),3072,48),('left',(-1,0,0),(0,0,1),2048,36),('right',(1,0,0),(0,0,1),2048,36),('up',(0,0,1),(0,-1,0),1536,28),('down',(0,0,-1),(0,1,0),1024,28),('back',(0,-1,0),(0,0,1),1024,32)]
    for n,d,u,s,spp in faces:
        if os.path.exists(O+n+'.png'): continue
        look(d,u); shot(O+n+'.png',s*Q,s*Q,spp); print('DONE',n,flush=True)
if mode=='weapon':
    for o in S.collection.objects:
        if o.type=='MESH': o.visible_camera=False
    S.render.film_transparent=True; S.render.image_settings.color_mode='RGBA'
    def wm(col,met,rough,bump,emis=0):
        def f(t,p,out):
            p.inputs['Base Color'].default_value=(*col,1); p.inputs['Metallic'].default_value=met
            if emis: p.inputs['Emission Color'].default_value=(*col,1); p.inputs['Emission Strength'].default_value=emis
            n=N(t,'ShaderNodeTexNoise'); n.inputs['Scale'].default_value=60; n.inputs['Detail'].default_value=8; c=N(t,'ShaderNodeTexCoord'); t.links.new(c.outputs['Object'],n.inputs['Vector'])
            t.links.new(math_(t,'MULTIPLY_ADD',n.outputs[0],.3,rough-.15),p.inputs['Roughness'])
            if bump: n2=N(t,'ShaderNodeTexNoise'); n2.inputs['Scale'].default_value=900; t.links.new(c.outputs['Object'],n2.inputs['Vector']); b=N(t,'ShaderNodeBump'); b.inputs['Strength'].default_value=bump; b.inputs['Distance'].default_value=.0006; t.links.new(n2.outputs[0],b.inputs['Height']); t.links.new(b.outputs[0],p.inputs['Normal'])
        return f
    WM={'#8f979c':mat('steel',wm((.5,.52,.54),1,.28,0)),'#24282b':mat('dark',wm((.05,.055,.06),.75,.4,0)),'#34383a':mat('poly',wm((.035,.037,.04),0,.62,.5)),'#b9ffe0':mat('trit',wm((.3,1,.65),0,.5,0,3))}
    root=bpy.data.objects.new('root',None); S.collection.objects.link(root); root.parent=co; slide=bpy.data.objects.new('slide',None); S.collection.objects.link(slide); slide.parent=root
    for part in json.load(open(A+'weapon.json')):
        P=part['p']; me=bpy.data.meshes.new('w'); vs=[(P[i],P[i+1],P[i+2]) for i in range(0,len(P),3)]; me.from_pydata(vs,[],[(i,i+1,i+2) for i in range(0,len(vs),3)])
        bm=bmesh.new(); bm.from_mesh(me); bmesh.ops.remove_doubles(bm,verts=bm.verts,dist=1e-5); bmesh.ops.recalc_face_normals(bm,faces=bm.faces); bm.to_mesh(me); bm.free()
        for f in me.polygons: f.use_smooth=True
        me.set_sharp_from_angle(angle=math.radians(38)); me.materials.append(WM[part['color']]); o=bpy.data.objects.new('w',me); S.collection.objects.link(o); o.parent=slide if part['slide'] else root
    bpy.ops.mesh.primitive_cylinder_add(vertices=32,radius=.0071,depth=.16); br=bpy.context.object; br.data.materials.append(WM['#8f979c']); br.parent=root; br.location=(0,.014,-.138)
    kl=bpy.data.lights.new('k','AREA'); kl.energy=1.3; kl.size=.5; kl.color=(.8,.9,1); ko=bpy.data.objects.new('k',kl); S.collection.objects.link(ko); ko.parent=co; ko.location=(-.35,.45,-.25); ko.rotation_euler=(Vector((.55,-.65,-.25))).to_track_quat('-Z','Y').to_euler()
    look((0,1,0),(0,0,1)); cam.sensor_fit='VERTICAL'; cam.angle=math.radians(58)
    X0,X1,Y1=.52,1.0,.66; S.render.use_border=True; S.render.use_crop_to_border=True; S.render.border_min_x=X0; S.render.border_max_x=X1; S.render.border_min_y=0; S.render.border_max_y=Y1
    from bpy_extras.object_utils import world_to_camera_view as wcv
    info={'x0':X0,'x1':X1,'y1':Y1,'frames':[]}
    K=[0,1,.72,.48,.28,.12] if mode=='weapon' and Q>=.9 else [0,1]
    for i,k in enumerate(K):
        root.location=(.235,-.225,-.5+k*.05); root.rotation_euler=(.05+k*.09,.13,0); root.scale=(1.12,)*3; slide.location=(0,0,k*.055); bpy.context.view_layer.update()
        shot(O+f'gun{i}.png',2560*Q,1440*Q,40); m=wcv(S,co,root.matrix_world@Vector((0,.014,-.232))); info['frames'].append([m.x,m.y]); print('DONE gun',i,flush=True)
    json.dump(info,open(O+'gun.json','w'))
