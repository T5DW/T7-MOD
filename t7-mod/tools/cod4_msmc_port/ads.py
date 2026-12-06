"""Convert the two COD4 MSMC iron-sight XAnims to T7 viewmodel overlays."""
import json
import struct

import numpy as np
from scipy.spatial.transform import Rotation, Slerp


def read_torso(path):
    data = path.read_bytes()
    version, frames, bones, fps = struct.unpack_from('<3H2xH', data)
    if version != 17 or bones != 1 or data[12:22] != b'tag_torso\0':
        raise ValueError(f'Unexpected COD4 torso clip in {path}')
    offset = 22

    def take(dtype, count):
        nonlocal offset
        result = np.frombuffer(data, dtype, count, offset)
        offset += result.nbytes
        return result

    def frame_indices():
        count = int(take('<u2', 1)[0])
        indices = take('u1', count)
        if indices[0] != 0 or indices[-1] != frames-1 or not np.all(np.diff(indices.astype(int)) > 0):
            raise ValueError(f'Invalid sparse frames in {path}')
        return indices

    rot_keys = frame_indices()
    xyz = take('<i2', 3*len(rot_keys)).reshape(-1, 3) / 32768.
    quats = np.column_stack([xyz, np.sqrt(1 - (xyz*xyz).sum(axis=1))])
    pos_keys = frame_indices()
    if take('u1', 1)[0] != 1:
        raise ValueError('Expected byte-quantized COD4 translations')
    minimum, span = take('<f4', 6).reshape(2, 3)
    pos = minimum + take('u1', 3*len(pos_keys)).reshape(-1, 3) * (span / 255.)
    if data[offset:] != b'\0':
        raise ValueError(f'Unexpected trailing data in {path}')
    keys = np.union1d(rot_keys, pos_keys)
    return keys, Slerp(rot_keys, Rotation.from_quat(quats))(keys).as_quat(), np.column_stack(
        [np.interp(keys, pos_keys, axis) for axis in pos.T]), fps


def write_ads(folder, archive, scene):
    idle = next(a for a in scene.j['animations'] if a['name'] == 'msmc__idle')
    nodes = [dict(n) for n in scene.nodes]
    for channel in idle['channels']:
        target = channel['target']
        nodes[target['node']][target['path']] = scene.accessor(idle['samplers'][channel['sampler']]['output'])[0]
    world = scene.global_matrices([scene.matrix(n) for n in nodes])
    hip = np.linalg.solve(world[scene.byname['tag_camera']], world[scene.byname['tag_weapon']])
    # Center of the flat top of the front blade, measured on the bare COD4 mesh.
    post = hip[:3,:3] @ [7.329, 0., 3.843] + hip[:3,3] / .0254
    for suffix in ('ads_up', 'ads_down'):
        keys, quat, translation, fps = read_torso(archive/'xanim'/('viewmodel_msmc_'+suffix))
        start, end = (0,-1) if suffix == 'ads_up' else (-1,0)
        offset = translation - translation[start]
        # Preserve the original fore/aft travel, roll, timing and component curves.
        offset[:,1:] *= -post[1:] / offset[end,1:]
        # In the Aug 21 capture the rear ears span 66 px across 0.652 inches.
        # Their tips are at y=215; the viewport center is y=375. At full
        # aim the ears should stand 0.100 inches above the front post.
        progress = (translation[:,0]-translation[start,0]) / (translation[end,0]-translation[start,0])
        offset[:,2] -= ((375.-215.) * .652 / 66. - .100) * progress
        minimum = offset.min(axis=0)
        scale = np.ptp(offset, axis=0) / 65535.
        quant = np.rint((offset-minimum)/np.where(scale,scale,1)).clip(0,65535).astype('<u2')
        source = 'am_t6_msmc_'+suffix
        frames = int(keys[-1])
        stream = dict(name='t5dw_'+source, source=source, fps=int(fps), frames=frames,
                      loop=False, adsTorsoDelta=True, bones=['tag_torso'], keyFrames=keys.tolist(),
                      dataBytes=(keys.tobytes()+b'\0'+keys.tobytes()).hex(),
                      dataShort=struct.pack('<HH', len(keys)-1, len(keys)-1).hex(),
                      dataInt=np.concatenate([minimum,scale]).astype('<f4').tobytes().hex(),
                      randomShort=(quat.astype('<f2').tobytes()+quant.tobytes()).hex(), soundNotes=[])
        (folder/'animations'/(source+'.json')).write_text(json.dumps(stream,separators=(',',':')))
