from prepared_msmc import *
import os
os.chdir(Path(__file__).resolve().parent)
from PIL import Image
from collections import defaultdict
import shutil,hashlib
out=Path('output/.t7mp-mod/assets/models/msmc');out.mkdir(parents=True,exist_ok=True)
v=Scene('upload/msmc.view.bin');w=Scene('upload/msmc.world.bin');skin=v.j['skins'][0]
ib=v.accessor(skin['inverseBindMatrices']).reshape(-1,4,4).transpose(0,2,1)
joints=skin['joints'];jointByName={v.nodes[n]['name']:i for i,n in enumerate(joints)}
rootInverse=ib[jointByName['tag_weapon']]
# Establish the world attachment frame from identical authored receiver vertices.
vp=next(x for x in v.meshes() if v.j['materials'][x[2]['material']]['name'].endswith('camo2'))
wp=next(x for x in w.meshes() if w.j['materials'][x[2]['material']]['name'].endswith('camo2'))
V=v.accessor(vp[2]['attributes']['POSITION']);V=(rootInverse@np.c_[V,np.ones(len(V))].T).T[:,:3]
W=w.accessor(wp[2]['attributes']['POSITION']);W=(w.globals[wp[0]]@np.c_[W,np.ones(len(W))].T).T[:,:3]
assert V.shape==W.shape
U,S,VT=np.linalg.svd((W-W.mean(0)).T@(V-V.mean(0)));R=VT.T@U.T;T=V.mean(0)-R@W.mean(0)
assert np.linalg.det(R)>0.999 and np.max(np.linalg.norm(W@R.T+T-V,axis=1))<1e-5
worldFrame=np.eye(4);worldFrame[:3,:3]=R;worldFrame[:3,3]=T
names=['tag_weapon','j_bolt','j_stock','tag_brass','tag_flash','tag_rails','j_bolt_lever','j_ring','tag_clip','tag_bullet']
binds=[rootInverse@np.linalg.inv(ib[jointByName[n]]) for n in names]
parents=[-1,0,0,0,0,0,1,2,0,8]
def skeleton(names,binds,parents):
 local=[np.linalg.inv(binds[p])@b if p>=0 else b for b,p in zip(binds,parents)]
 return {'names':names,'parents':bytes(i-p for i,p in enumerate(parents) if p>=0).hex(),
 'rotations':b''.join(struct.pack('<4e',*Rotation.from_matrix(m[:3,:3]).as_quat()) for m,p in zip(local,parents) if p>=0).hex(),
 'translations':b''.join(struct.pack('<3f',*(m[:3,3]/.0254)) for m,p in zip(local,parents) if p>=0).hex(),
 'baseMatrices':b''.join(struct.pack('<8f',*Rotation.from_matrix(m[:3,:3]).as_quat(),*(m[:3,3]/.0254),2) for m in binds).hex()}
def rgba(folder,name,im):
 im=im.convert('RGBA');(folder/(name+'.rgba')).write_bytes(struct.pack('<II',*im.size)+im.tobytes())
def build(scene,folder,view):
 folder.mkdir(parents=True,exist_ok=True);groups=defaultdict(list);sourceTriangles=0;meshCount=0
 image=Image.open(io.BytesIO(scene.image(0))).convert('RGBA');atlas=Image.new('RGBA',(image.width*2,image.height),(31,33,31,255));atlas.paste(image,(0,0))
 rgba(folder,'color',atlas)
 for name,col in [('normal',(128,128,255,255)),('gloss',(133,133,133,255)),('ao',(255,255,255,255)),('mask',(0,0,0,255))]:rgba(folder,name,Image.new('RGBA',(1,1),col))
 for node,n,p in scene.meshes():
  # The game's existing first-person hands remain a separate engine model.
  if view and n.get('name')=='Animated hands':continue
  meshCount+=1;mat=scene.j['materials'][p['material']];attrs=p['attributes']
  points=scene.accessor(attrs['POSITION']);normal=scene.accessor(attrs['NORMAL']);uv=scene.accessor(attrs['TEXCOORD_0'])
  matrix=rootInverse if view else worldFrame@scene.globals[node]
  points=(matrix@np.c_[points,np.ones(len(points))].T).T[:,:3]/.0254
  normal=normal@np.linalg.inv(matrix[:3,:3]);normal/=np.linalg.norm(normal,axis=1)[:,None]
  # Use a single atlas while preserving textured and solid-colour materials.
  if 'baseColorTexture' in mat['pbrMetallicRoughness']:uv[:,0]*=.5
  else:uv[:]=[.75,.5]
  ids=scene.accessor(attrs['JOINTS_0']).astype(int) if view else np.zeros((len(points),4),dtype=int)
  weights=scene.accessor(attrs['WEIGHTS_0']) if view else np.tile([1.,0,0,0],(len(points),1))
  faces=scene.accessor(p['indices']).reshape(-1,3);sourceTriangles+=len(faces)
  for face in faces:
   boneIds=[]
   for vertex in face:
    joint=int(ids[vertex,np.argmax(weights[vertex])]);boneIds.append(names.index(v.nodes[joints[joint]]['name']) if view else 0)
   assert len(set(boneIds))==1,'Mixed rigid triangle needs skin conversion'
   bone=boneIds[0]
   orders=[(face,1)]
   if mat.get('doubleSided'):orders.append((face[::-1],-1))
   for order,sign in orders:
    ps=points[order];us=uv[order];a=us[1]-us[0];b=us[2]-us[0];det=a[0]*b[1]-a[1]*b[0]
    tangent=((ps[1]-ps[0])*b[1]-(ps[2]-ps[0])*a[1])/det if abs(det)>1e-9 else np.array([1.,0,0])
    bitangent=((ps[2]-ps[0])*a[0]-(ps[1]-ps[0])*b[0])/det if abs(det)>1e-9 else np.array([0.,1,0])
    for vertex in order:
     norm=normal[vertex]*sign;t=tangent-norm*np.dot(norm,tangent);t/=max(np.linalg.norm(t),1e-8)
     pack=lambda q:sum(max(0,min(1023,round(float(c)*511+512)))<<(10*k) for k,c in enumerate(q))
     groups[bone].append((struct.pack('<3f',*points[vertex]),struct.pack('<4B2eII',255,255,255,255,*uv[vertex],pack(norm),pack(t)|((2 if np.dot(np.cross(norm,t),bitangent)<0 else 0)<<30)),struct.pack('<4B4H',255,0,0,0,bone,0,0,0)))
 vertices=[];indices=[];surfaces=[]
 for bone,chunk in sorted(groups.items()):
  surfaces.append({'bone':bone,'vertexFirst':len(vertices),'vertexCount':len(chunk),'indexFirst':len(indices),'triangleCount':len(chunk)//3});vertices.extend(chunk);indices.extend(range(len(chunk)))
 assert len(vertices)<65536
 mesh=b'MSMC0001'+struct.pack('<II',len(vertices),len(indices)//3)+b''.join(p for p,a,w in vertices)+b''.join(a for p,a,w in vertices)+b''.join(w for p,a,w in vertices)+struct.pack('<'+'H'*len(indices),*indices)
 (folder/'mesh.bin').write_bytes(mesh);(folder/'surfaces.json').write_text(json.dumps(surfaces,indent=2))
 (folder/'skeleton.json').write_text(json.dumps(skeleton(names,binds,parents) if view else skeleton(['tag_weapon'],[np.eye(4)],[-1]),indent=2))
 return {'sourceMeshes':meshCount,'sourceTriangles':sourceTriangles,'renderTriangles':len(indices)//3,'vertices':len(vertices),'parts':len(surfaces)}
manifest={'view':build(v,out,True),'world':build(w,out/'world',False),'units':'metres converted to game inches','doubleSided':'preserved by reversed back faces','hands':'existing game hands retained'}
# Convert the supplied local TRS animation channels directly. The exported
# camera-root axis conversion is removed, while the authored bone poses remain.
animFolder=out/'animations';animFolder.mkdir(exist_ok=True);catalog=[]
for clip in v.j['animations']:
 channels={};end=0
 for c in clip['channels']:
  sampler=clip['samplers'][c['sampler']];times=v.accessor(sampler['input']).ravel();values=v.accessor(sampler['output']);end=max(end,float(times[-1]));channels[(c['target']['node'],c['target']['path'])]=(times,values,sampler.get('interpolation','LINEAR'))
 fps=30;frames=round(end*fps);assert 1<frames<255
 keys=list(range(0,frames+1,2))
 if keys[-1]!=frames:keys.append(frames)
 sample=np.array(keys)/fps
 # Parent-first names also work with the engine's name-based binding.
 order=[]
 def visit(i):
  if i in joints:order.append(i)
  for child in v.nodes[i].get('children',[]):visit(child)
 for i in joints:
  if v.parents.get(i) not in joints:visit(i)
 # Camera and torso-root poses belong to the game's player rig. In
 # this export tag_cambone contains an absolute 60-inch camera offset.
 blocked={'tag_view','tag_ads','tag_cambone','tag_camera','tag_torso'}
 order=[node for node in order if v.nodes[node]['name'] not in blocked]
 rotations=[];translations=[]
 for node in order:
  n=v.nodes[node];parts={}
  for path,default in [('translation',[0,0,0]),('rotation',[0,0,0,1])]:
   default=n.get(path,default)
   if (node,path) not in channels:values=np.tile(default,(len(keys),1))
   else:
    times,vs,interpolation=channels[(node,path)];assert interpolation in ['LINEAR','STEP']
    if interpolation=='STEP':values=vs[np.maximum(0,np.searchsorted(times,sample,side='right')-1)]
    elif path=='rotation':values=Slerp(times,Rotation.from_quat(vs))(np.clip(sample,times[0],times[-1])).as_quat()
    else:values=np.array([np.interp(sample,times,vs[:,k]) for k in range(3)]).T
   parts[path]=values
  qs=parts['rotation'];ts=parts['translation']
  if v.parents.get(node) not in joints:
   bind=v.locals[node];rot=Rotation.from_matrix(bind[:3,:3]);qs=(rot.inv()*Rotation.from_quat(qs)).as_quat();ts=(ts-bind[:3,3])@rot.as_matrix()
  for i in range(1,len(qs)):
   if np.dot(qs[i-1],qs[i])<0:qs[i]=-qs[i]
  rotations.append(qs);translations.append(ts/.0254)
 dataB=bytearray();dataS=bytearray();random=bytearray();dataI=bytearray()
 for qs in rotations:dataS+=struct.pack('<H',len(keys)-1);dataB+=bytes(keys);random+=np.asarray(qs,dtype='<f2').tobytes()
 for bone,ts in enumerate(translations):
  lo=ts.min(0);scale=(ts.max(0)-lo)/65535;quant=np.round((ts-lo)/np.where(scale>0,scale,1)).clip(0,65535).astype('<u2');dataB.append(bone);dataB+=bytes(keys);dataS+=struct.pack('<H',len(keys)-1);dataI+=struct.pack('<6f',*lo,*scale);random+=quant.tobytes()
 suffix=clip['name'].removeprefix('msmc__');source='am_t6_msmc_'+suffix;name='t5dw_'+source
 row={'name':name,'source':source,'frames':frames,'fps':fps,'loop':suffix in ['idle','sprint_loop','crawl_forward','crawl_back','crawl_left','crawl_right','slide_loop'],'keyFrames':keys,'bones':[v.nodes[i]['name'] for i in order],'dataBytes':dataB.hex(),'dataShort':dataS.hex(),'dataInt':dataI.hex(),'randomShort':random.hex(),'soundNotes':[]}
 (animFolder/(source+'.json')).write_text(json.dumps(row,separators=(',',':')));catalog.append({'name':name,'source':source,'seconds':frames/fps})
(out/'animations.json').write_text(json.dumps(catalog,indent=2));manifest['animations']=len(catalog);manifest['excludedPlayerRigTracks']=sorted(blocked)
for name in ['msmc.view.bin','msmc.world.bin']:
 manifest[name]=hashlib.sha256(Path('upload',name).read_bytes()).hexdigest()
(out/'port-manifest.json').write_text(json.dumps(manifest,indent=2))
shutil.copytree('sounds',out/'sounds',dirs_exist_ok=True)
shutil.copytree('gsc',out.parents[2]/'gsc',dirs_exist_ok=True)
print(json.dumps(manifest,indent=2))
