import gzip,json,struct,base64,io
from pathlib import Path
import numpy as np
from scipy.spatial.transform import Rotation,Slerp
class Scene:
 def __init__(self,path):
  data=gzip.decompress(Path(path).read_bytes());assert data[:4]==b'glTF'
  assert struct.unpack_from('<II',data,4)==(2,len(data))
  at=12;self.bin=None
  while at<len(data):
   size,kind=struct.unpack_from('<II',data,at);chunk=data[at+8:at+8+size];at+=8+size
   if kind==0x4e4f534a:self.j=json.loads(chunk)
   elif kind==0x004e4942:self.bin=chunk
  assert self.bin is not None
  self.nodes=self.j['nodes'];self.parents={c:i for i,n in enumerate(self.nodes) for c in n.get('children',[])}
  self.byname={n.get('name'):i for i,n in enumerate(self.nodes)}
  self.locals=[self.matrix(n) for n in self.nodes];self.globals=self.global_matrices(self.locals)
 def matrix(self,n):
  if 'matrix'in n:return np.array(n['matrix']).reshape(4,4).T
  m=np.eye(4);m[:3,:3]=Rotation.from_quat(n.get('rotation',[0,0,0,1])).as_matrix()@np.diag(n.get('scale',[1,1,1]));m[:3,3]=n.get('translation',[0,0,0]);return m
 def global_matrices(self,local):
  cache={}
  def get(i):
   if i not in cache:cache[i]=(get(self.parents[i]) if i in self.parents else np.eye(4))@local[i]
   return cache[i]
  return [get(i) for i in range(len(local))]
 def accessor(self,k):
  a=self.j['accessors'][k];v=self.j['bufferViews'][a['bufferView']];dtype=np.dtype({5120:'i1',5121:'u1',5122:'<i2',5123:'<u2',5125:'<u4',5126:'<f4'}[a['componentType']]);width={'SCALAR':1,'VEC2':2,'VEC3':3,'VEC4':4,'MAT4':16}[a['type']];stride=v.get('byteStride',dtype.itemsize*width);start=v.get('byteOffset',0)+a.get('byteOffset',0)
  result=np.ndarray((a['count'],width),dtype=dtype,buffer=self.bin,offset=start,strides=(stride,dtype.itemsize)).copy()
  if a.get('normalized') and dtype.kind in 'iu':result=result.astype(float)/np.iinfo(dtype).max
  return result
 def meshes(self):
  for i,n in enumerate(self.nodes):
   if 'mesh' not in n:continue
   for part in self.j['meshes'][n['mesh']]['primitives']:
    assert part.get('mode',4)==4
    yield i,n,part
 def image(self,index):
  image=self.j['images'][index]
  v=self.j['bufferViews'][image['bufferView']];p=v.get('byteOffset',0);return self.bin[p:p+v['byteLength']]
if __name__=='__main__':
 for kind in ['view','world']:
  s=Scene('upload/msmc.'+kind+'.bin');print(kind)
  for i,n,p in s.meshes():print(n['name'],s.j['materials'][p['material']]['name'],s.accessor(p['attributes']['POSITION']).shape,len(s.accessor(p['indices'])))
