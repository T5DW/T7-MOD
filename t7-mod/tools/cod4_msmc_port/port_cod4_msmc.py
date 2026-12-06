from cod4_reader import *
from ads import write_ads
from prepared_msmc import Scene
from pathlib import Path
from PIL import Image
import io,json,shutil,hashlib
here=Path(__file__).resolve().parent
prepared=here.parent/'prepared_msmc_port'
out=here/'output/.t7mp-mod/assets/models/msmc';out.mkdir(parents=True,exist_ok=True)
base=prepared/'output/.t7mp-mod/assets/models/msmc'
if not (base/'animations.json').is_file():
 raise SystemExit('Run tools/prepared_msmc_port/port.py first to build the animation input.')
def iwi(path):
 b=Path(path).read_bytes();assert b[:4]==b'IWi\x06';fmt=b[4];w,h=struct.unpack_from('<HH',b,6);four={11:b'DXT1',12:b'DXT3',13:b'DXT5'}[fmt];size=max(1,(w+3)//4)*max(1,(h+3)//4)*(8 if fmt==11 else 16)
 header=struct.pack('<7I',124,0x81007,h,w,size,0,1)+bytes(44)+struct.pack('<II4sIIIII',32,4,four,0,0,0,0,0)+struct.pack('<5I',0x1000,0,0,0,0)
 return Image.open(io.BytesIO(b'DDS '+header+b[-size:])).convert('RGBA')
color=iwi(root/'images/mtl_smg_msmc_col.iwi')
normal=iwi(root/'images/mtl_smg_msmc_nml.iwi');normal=np.array(normal);x=normal[:,:,3].astype(float)/127.5-1;y=normal[:,:,1].astype(float)/127.5-1;z=np.sqrt(np.maximum(0,1-x*x-y*y));normal=np.stack([(x+1)*127.5,(y+1)*127.5,(z+1)*127.5,np.ones_like(z)*255],2).clip(0,255).astype('u1');normal=Image.fromarray(normal)
spec=iwi(next((root/'images').glob('~mtl_smg_msmc*')));gloss=Image.merge('RGBA',(spec.getchannel('A'),)*3+(Image.new('L',spec.size,255),))
def rgba(folder,name,image):
 (folder/(name+'.rgba')).write_bytes(struct.pack('<II',*image.size)+image.convert('RGBA').tobytes())
private={'j_gun':'tag_weapon','j_bolt':'t7mp_msmc_bolt','j_stock':'t7mp_msmc_stock','tag_clip':'t7mp_msmc_clip','j_ring':'t7mp_msmc_ring','j_bolt_lever':'t7mp_msmc_bolt_lever','tag_sights':'t7mp_msmc_sights','tag_holo':'t7mp_msmc_holo','tag_reflex':'t7mp_msmc_reflex','tag_silencer':'t7mp_msmc_silencer'}
report={}
for kind,modelname,folder in [('view','viewmodel_bo2_msmc',out),('world','worldmodel_bo2_msmc',out/'world')]:
 folder.mkdir(parents=True,exist_ok=True);bones=parts(modelname+'1');mat=materials(modelname);surf=surfaces(modelname+'1');verts=[];indices=[];groups=[];preview=[]
 for label,s in zip(mat,surf):
  if label!='mtl_smg_msmc':continue # No unselected silencer, reflex or holo.
  # COD4 rigid surfaces explicitly name their bone in the surface header.
  used={v['weights'][0][0] for v in s['vertices']};assert len(used)==1;bone=next(iter(used));assert all(len(v['weights'])==1 for v in s['vertices'])
  chunk=[]
  for v in s['vertices']:
   n=v['n']/max(np.linalg.norm(v['n']),1e-8);t=np.cross(n,[0,0,1])
   if np.linalg.norm(t)<1e-5:t=np.cross(n,[0,1,0])
   t/=max(np.linalg.norm(t),1e-8)
   pack=lambda q:sum(max(0,min(1023,round(float(c)*511+512)))<<(10*k) for k,c in enumerate(q))
   chunk.append((struct.pack('<3f',*v['p']),struct.pack('<4B2eII',255,255,255,255,*v['uv'],pack(n),pack(t)),struct.pack('<4B4H',255,0,0,0,bone,0,0,0)))
  count=len(chunk);faces=s['triangles'];assert faces.max()<count
  groups.append({'bone':bone,'vertexFirst':len(verts),'vertexCount':count,'indexFirst':len(indices),'triangleCount':len(faces)});verts.extend(chunk);indices.extend(faces.ravel())
  preview.append({'positions':[v['p'].tolist() for v in s['vertices']],'uv':[v['uv'].tolist() for v in s['vertices']],'faces':faces.tolist()})
 v=len(verts);f=len(indices)//3
 (folder/'mesh.bin').write_bytes(b'MSMC0001'+struct.pack('<II',v,f)+b''.join(p for p,a,w in verts)+b''.join(a for p,a,w in verts)+b''.join(w for p,a,w in verts)+struct.pack('<'+'H'*len(indices),*indices))
 (folder/'surfaces.json').write_text(json.dumps(groups,indent=2))
 names=[private.get(b['name'],b['name']) for b in bones]
 assert names[0]=='tag_weapon' and len(names)==len(set(names))
 skeleton={'names':names,'parents':bytes(i-b['parent'] for i,b in enumerate(bones) if b['parent']>=0).hex(),'rotations':b''.join(struct.pack('<4e',*b['q']) for b in bones if b['parent']>=0).hex(),'translations':b''.join(struct.pack('<3f',*b['p']) for b in bones if b['parent']>=0).hex(),'baseMatrices':b''.join(struct.pack('<8f',*Rotation.from_matrix(b['world'][:3,:3]).as_quat(),*b['world'][:3,3],2) for b in bones).hex()}
 (folder/'skeleton.json').write_text(json.dumps(skeleton,indent=2));(folder/'preview-mesh.json').write_text(json.dumps(preview,separators=(',',':')))
 for name,im in [('color',color),('normal',normal),('gloss',gloss),('ao',Image.new('RGBA',(1,1),(255,255,255,255))),('mask',Image.new('RGBA',(1,1),(0,0,0,255)))]:rgba(folder,name,im)
 report[kind]={'source':'COD4 '+modelname,'vertices':v,'triangles':f,'parts':len(groups),'bones':len(bones),'maxPartVertices':max(g['vertexCount'] for g in groups)}
# Retarget the existing imported MSMC motion onto the COD4 bind skeleton.
# Private deform joints avoid merging with the retained player-hand skeleton.
source=Scene(prepared/'upload/msmc.view.bin');codBones={b['name']:b for b in parts('viewmodel_bo2_msmc1')};mapping={'tag_rails':'tag_sights',**{name:name for name in codBones if name!='j_gun'}}
animdir=out/'animations';animdir.mkdir(exist_ok=True)
for file in (base/'animations').glob('*.json'):
 j=json.loads(file.read_text());n=len(j['keyFrames']);count=len(j['bones']);q=np.frombuffer(bytes.fromhex(j['randomShort'])[:count*n*8],dtype='<f2').astype(float).reshape(count,n,4).copy();ints=np.frombuffer(bytes.fromhex(j['dataInt']),dtype='<f4').reshape(count,6);qt=np.frombuffer(bytes.fromhex(j['randomShort'])[count*n*8:],dtype='<u2').reshape(count,n,3);trans=ints[:,:3,None].transpose(0,2,1)+qt*ints[:,3:,None].transpose(0,2,1);names=j['bones'].copy()
 for k,old in enumerate(names):
  if old not in mapping:continue
  dest=mapping[old]
  src=source.locals[source.byname[old]]
  target=codBones[dest]
  delta=Rotation.from_quat(target['q'])*Rotation.from_matrix(src[:3,:3]).inv()
  q[k]=(delta*Rotation.from_quat(q[k])).as_quat()
  # T7 adds the model's local translation to the sampled XAnim translation.
  # Encode motion from rest. skeleton.json already contains the COD4 rest offset.
  trans[k]=delta.apply(trans[k]-src[:3,3]/.0254)
  names[k]=private.get(dest,dest)
 assert names.count('tag_weapon')==1 and len(names)==len(set(names))
 db=bytearray();ds=bytearray();ri=bytearray();di=bytearray()
 for row in q:ds+=struct.pack('<H',n-1);db+=bytes(j['keyFrames']);ri+=np.asarray(row,dtype='<f2').tobytes()
 for bone,row in enumerate(trans):
  lo=row.min(0);scale=(row.max(0)-lo)/65535;quant=np.round((row-lo)/np.where(scale>0,scale,1)).clip(0,65535).astype('<u2');db.append(bone);db+=bytes(j['keyFrames']);ds+=struct.pack('<H',n-1);di+=struct.pack('<6f',*lo,*scale);ri+=quant.tobytes()
 j.update(weaponPoseVersion=2,bones=names,dataBytes=db.hex(),dataShort=ds.hex(),dataInt=di.hex(),randomShort=ri.hex());(animdir/file.name).write_text(json.dumps(j,separators=(',',':')))
write_ads(out,root,source)
shutil.copy(base/'animations.json',out/'animations.json');shutil.copytree(base/'sounds',out/'sounds',dirs_exist_ok=True)
for src,dst in [('weap_msmc_fire.wav','shot'),('weap_smg_mag_in.wav','mag_in'),('weap_smg_mag_out.wav','mag_out'),('weap_smg_pull_charge.wav','bolt_back'),('weap_smg_charge.wav','bolt_forward')]:shutil.copy(root/'sound/weapons/msmc'/src,out/'sounds'/('wpn_t6_msmc_'+dst+'.wav'))
shutil.copytree(base.parents[2]/'gsc',out.parents[2]/'gsc',dirs_exist_ok=True)
report['notes']=['geometry and materials from COD4 archive','deform joints isolated from game hand skeleton','COD4 header rigid-bone indices preserved','compact original vertices, source-local indices','existing MSMC clips retargeted to COD4 bind pose','hand/camera-root filter and resident texture fix retained'];(out/'port-manifest.json').write_text(json.dumps(report,indent=2));print(json.dumps(report,indent=2))
