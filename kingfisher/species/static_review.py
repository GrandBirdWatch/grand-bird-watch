"""Produce side-by-side, offline photographic checks from the final skinned GLBs.

Full-length views scale on projected bill-to-tail extent. Face views use the
eye centre and tip as anchors, allowing a *rigid* camera roll and uniform zoom.
Never edit a silhouette in image space or smooth only the preview mesh.
"""
import argparse
from copy import deepcopy
from html import escape
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageFont
from scipy.spatial.transform import Rotation

from build_birds import (EXTRA, Model, blackbird_walk, bounds, clip, global_pose,
                         heron_rig, inverse_bind, nightjar, render)
from rig import skin

ROOT = Path(__file__).resolve().parents[2]
REF = ROOT / 'build/field-references'
OUT = ROOT / 'dist/GBW-Static-Review'
# path, source crop, eye/bill pixels INSIDE crop for heads.
# For bodies use absolute (bill x, rearmost feather x, crown y) in source.
PROFILES = {
    'blackbird': (
        ('refine/portraits/53-head.png', (280, 220, 1400, 850), (520, 261), (1055, 198),
         'Sun Jiao  ·  CC BY 4.0'),
        ('blackbird/Chinese_Blackbird,_Zhengzhou,_Henan,_China_07.jpg',
         (14, 54, 811, 590), (712, 110, 122), 'zinogre  ·  CC BY-SA 4.0')),
    'nightheron': (
        ('refine/heron/3.jpg', (1110, 210, 4010, 1810), (545, 270), (1081, 460),
         'Rhododendrites  ·  CC BY-SA 4.0'),
        ('refine/heron/full-prev.jpg', (33, 82, 920, 762), (137, 835, 161),
         'ramidos  ·  CC BY 4.0')),
    'nightjar': (
        ('refine/jotaka/profiles/19-0-original.jpg', (288, 286, 1138, 766),
         (375, 226), (128, 262), 'Kelvin Joshua Che  ·  CC BY-NC'),
        ('refine/jotaka/profiles/19-0-original.jpg',
         (278, 192, 2046, 1270), (416, 1960, 412), 'Kelvin Joshua Che  ·  CC BY-NC')),
}
# Heron head landmarks above are on a 1160 px inspection copy of the crop.
HEAD_WIDTH = dict(blackbird=1120, nightheron=1160, nightjar=850)
SPECIES = {s.code: s for s in EXTRA}


def stand(m, code, asleep=False):
    q = clip(m, 'perch', np.zeros(1), [89, 176])
    if code == 'nightheron':
        return heron_rig.ground_pose(m, q)
    if code == 'nightjar':
        return nightjar.sleep(m, q, np.zeros(1)) if asleep else q
    return blackbird_walk.ground_pose(m, q, np.array([.5]), 2.4)


def freeze(m, species, asleep=False, q=None):
    if q is None:
        q = stand(m, species.code, asleep)
    mat = global_pose(m, q)[0, m.g['skins'][0]['joints']] @ inverse_bind(m)
    flat = deepcopy(m)
    for _, a, _ in flat.parts():
        p, n = skin(m, a, mat)
        if not np.isfinite(p).all() or not np.isfinite(n).all():
            raise ValueError('Non-finite skinned bird')
        flat.view(a['POSITION'])[:] = p * species.scale
        flat.view(a['NORMAL'])[:] = n / np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1.e-9)
        bounds(flat, a)
        for key in list(a):
            if key.startswith(('JOINTS_', 'WEIGHTS_')):
                del a[key]
    # Bake an ordinary static GLB in metres. No viewer-specific pose,
    # eight-influence skin support, or external animation file required.
    g = flat.g
    del g['skins']
    g['nodes'] = [dict(name=mesh['name'], mesh=i) for i, mesh in enumerate(g['meshes'])]
    g['scenes'] = [dict(nodes=list(range(len(g['nodes']))))]
    g['scene'] = 0
    for material in g['materials']:
        material.pop('normalTexture', None)
    return flat


def points(model):
    return {name: model.view(a['POSITION']).astype(float) for name, a, _ in model.parts()}


def head_view(model, w, h, eye_px, bill, camera=None):
    pts = points(model)
    shell, eyes = pts['body'], pts['teeth']
    tip = shell[shell[:, 2].argmax()]
    sign = np.sign(bill[0]-eye_px[0])
    eye = eyes[np.argsort(eyes[:, 0]*sign)[:17]].mean(0)
    # A three-quarter shot needs a yaw before the same two-point alignment.
    basis = np.eye(3)
    if camera is not None:
        view = np.asarray(camera, dtype=float) / np.linalg.norm(camera)
        right = np.cross([0., 1., 0.], view)
        right /= np.linalg.norm(right)
        basis = np.stack((-sign*view, np.cross(view, right), sign*right))
    delta = basis @ (tip-eye)
    line = np.subtract(bill, eye_px)
    zoom = np.linalg.norm(line)/np.linalg.norm(delta[1:])
    roll = np.arctan2(delta[1], delta[2]) + np.arctan2(line[1], sign*line[0])
    r = Rotation.from_rotvec([roll, 0., 0.]).as_matrix() @ basis
    stage = deepcopy(model)
    for _, a, _ in stage.parts():
        v = stage.view(a['POSITION'])
        n = stage.view(a['NORMAL'])
        v[:] = (v-eye) @ r.T
        n[:] = n @ r.T
    center = np.array([0., (eye_px[1]-.5*h)/zoom, sign*(.5*w-eye_px[0])/zoom])
    return render(stage, False, w, h, direction=(-sign, 0, 0), center=center, span=w/zoom)


def aligned(model, code, mode):
    path, box, *anchors, credit = PROFILES[code][mode]
    ref = Image.open(REF / path).convert('RGB').crop(box)
    w = 1260
    h = round(ref.height / ref.width * w)
    if mode == 0:
        eye_px, bill = np.asarray(anchors, dtype=float) * (w / HEAD_WIDTH[code])
        pic = head_view(model, w, h, eye_px, bill)
    else:
        pts = points(model)
        shell = pts['body']
        tip = shell[shell[:, 2].argmax()]
        bill, rear, top = (np.array(anchors[0]) - [box[0], box[0], box[1]]) * (w/ref.width)
        sign = np.sign(bill-rear)
        length = tip[2] - pts['feather'][:, 2].min()
        zoom = abs(bill-rear) / length
        center = np.array([0., shell[:, 1].max()+(top-h*.5)/zoom, tip[2]+sign*(w*.5-bill)/zoom])
        pic = render(model, False, w, h, direction=(-sign, 0, 0), center=center, span=w/zoom)
    return ref.resize((w, h), Image.Resampling.LANCZOS), pic, credit


def orthographic(model, direction, w=950, h=670):
    p = np.concatenate(list(points(model).values()))
    v = np.array(direction, float)
    v /= np.linalg.norm(v)
    right = np.cross([0., 1., 0.], v)
    right /= np.linalg.norm(right)
    basis = np.stack((right, np.cross(v, right), v))
    lo, hi = (p @ basis.T).min(0), (p @ basis.T).max(0)
    center = ((lo + hi)*.5) @ basis
    span = max((hi-lo)[:2]*[1., w/h])*1.14
    return render(model, False, w, h, center=center, direction=v, span=span)


def text(canvas, x, y, s, size, color='#F1F2E9', bold=False):
    name = 'msyhbd.ttc' if bold else 'msyh.ttc'
    font = ImageFont.truetype(name, size)
    ImageDraw.Draw(canvas).text((x, y), s, font=font, fill=color, anchor='lm')


def sheet(row, code, mode):
    photo, model, credit = row
    w, h = photo.size
    out = Image.new('RGB', (2*w+12, h+206), '#132829')
    out.paste(photo, (0, 110))
    out.paste(model, (w+12, 110))
    label = ('头部', '全身')[mode]
    text(out, 38, 54, f'{SPECIES[code].chinese}   /   {label}实拍', 43, bold=True)
    text(out, w+50, 54, '静态模型', 43, '#A9DEC7', True)
    text(out, 38, h+156, credit+'   ·   原片裁切', 30)
    info = ('眼心与喙尖对齐，等比缩放并旋转视角', '按喙尾横距等比缩放，以头顶为准')[mode]
    text(out, w+50, h+156, info, 30)
    return out


def angles(m, code):
    out = Image.new('RGB', (1912, 1500), '#132829')
    for i, (v, title) in enumerate([((-1., .06, .67), '前侧'), ((.05, .12, 1.), '正面'),
                                    ((1., .13, -.6), '侧后'), ((-.62, 1.4, -.25), '背部')]):
        x, y = (i%2)*962, (i//2)*750
        text(out, x+25, y+39, SPECIES[code].chinese+'   /   '+title, 30, bold=True)
        out.paste(orthographic(m, v), (x, y+80))
    return out


def run(source, out, code):
    bird = SPECIES[code]
    folder = source/code if (source/code).is_dir() else source
    out.mkdir(exist_ok=True, parents=True)
    for variant in ('m', 'f'):
        source_name = bird.stem.replace('_m_', f'_{variant}_')+'.glb'
        asleep = code == 'nightjar' and variant == 'f'
        tag = code + ('-sleep' if asleep else '-female' if variant == 'f' else '')
        file = out / (tag+'.glb')
        still = freeze(Model(folder/source_name), bird, asleep)
        still.save(file)
        model = Model(file)
        for key, v in points(still).items():
            if not np.array_equal(v, points(model)[key]):
                raise ValueError('Static GLB failed round trip')
        orthographic(model, (-1., .08, .26), 1540, 1100).save(out/(tag+'.png'))
        if variant == 'f':
            continue
        angles(model, code).save(out/(tag+'-views.jpg'), quality=96, subsampling=0)
        for i, name in enumerate(('head', 'body')):
            row = aligned(model, code, i)
            for label, img in zip(('photo', 'render'), row[:2]):
                img.save(out/f'{tag}-{name}-{label}.jpg', quality=97, subsampling=0)
            sheet(row, code, i).save(out/f'{tag}-{name}.jpg', quality=97, subsampling=0)
        print('PASS', code, file)


def overview(out, mode):
    w = 778
    order = ('blackbird', 'nightheron', 'nightjar')
    heights = []
    for code in order:
        with Image.open(out/f'{code}-{mode}-render.jpg') as im:
            heights.append(round(w*im.height/im.width))
    board = Image.new('RGB', (2*w + 12, 116+sum(heights)+34), '#132829')
    text(board, 28, 41, '实拍', 30, bold=True)
    text(board, w+40, 41, '静态模型', 30, '#A9DEC7', True)
    y = 84
    for code, h in zip(order, heights):
        for i, tag in enumerate(('photo', 'render')):
            with Image.open(out/f'{code}-{mode}-{tag}.jpg') as im:
                board.paste(im.resize((w, h), Image.Resampling.LANCZOS), (i*(w+12), y))
        y += h+11
    photo = 'Sun Jiao' if mode == 'head' else 'zinogre'
    heron = 'Rhododendrites' if mode == 'head' else 'ramidos'
    text(board, 25, y+12, f'原片裁切   /   {photo}     ·     {heron}     ·     Kelvin Joshua Che         详见对照页中的原片和授权', 21)
    board.save(out/f'compare-{mode}.jpg', quality=96, subsampling=0)


def write_page(out):
    links = [('nightjar-call.png', '鸣叫张嘴特写'), ('nightjar-call-compare.jpg', '张口实拍对照'),
             ('nightjar-call-front.png', '斜前方'), ('nightjar-call-face.png', '正面'),
             ('nightjar-call-side.png', '正侧面'),
             ('nightjar-call-body.png', '鸣叫全身'), ('nightjar-call.glb', '张嘴姿态 GLB'),
             ('nightjar-tip.jpg', '喙尖修改前后')]
    items = []
    for file, label in links:
        if (out/file).is_file():
            attr = ' download' if file.endswith('.glb') else ''
            items.append(f'<a href="{file}"{attr}>{escape(label)}</a>')
    page = Path(__file__).with_suffix('.html').read_text(encoding='utf-8')
    (out/'index.html').write_text(page.replace('<!-- nightjar -->', ''.join(items)), encoding='utf-8')


if __name__ == '__main__':
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--source', type=Path, default=REF/'refine/studies')
    ap.add_argument('--output', type=Path, default=OUT)
    ap.add_argument('--species', choices=list(SPECIES), nargs='+', default=list(SPECIES))
    args = ap.parse_args()
    for name in args.species:
        run(args.source, args.output, name)
    if all((args.output/f'{key}-body.jpg').is_file() for key in SPECIES):
        for mode in ('head', 'body'):
            overview(args.output, mode)
        write_page(args.output)
