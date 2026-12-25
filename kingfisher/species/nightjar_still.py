"""Render the actual maximum gape of the recorded night call offline."""
import argparse
from pathlib import Path

import numpy as np
from PIL import Image
from scipy.spatial.transform import Rotation

from static_review import (OUT, REF, SPECIES, Model, clip, freeze, global_pose, head_view,
                           nightjar, orthographic, points, render, text, write_page)


def crop(m, direction, focus, span, w=1920, h=1280):
    # All stand-alone portraits use the exported pose and a level horizon.
    scale = SPECIES['nightjar'].scale
    return render(m, False, w, h, direction=direction, center=np.array(focus)*scale, span=span*scale)


def comparison(posed, reference, peak, out):
    """Use the last sharp open-bill frame before the blur at frame 119."""
    import cv2
    cap = cv2.VideoCapture(str(reference))
    try:
        if not cap.isOpened() or abs(cap.get(cv2.CAP_PROP_FPS)-30.) > .01:
            raise ValueError('Expected the 30 fps yeying.mp4 field clip')
        cap.set(cv2.CAP_PROP_POS_FRAMES, 118)
        ok, frame = cap.read()
        if not ok or frame.shape[:2] != (720, 1280):
            raise ValueError('Expected frame 118 at 1280 by 720')
    finally:
        cap.release()
    # Landmarks in the supplied 1280 x 720 frame, measured before the crop.
    x, y = 546, 255
    scale = 5
    w, h = 208 * scale, 140 * scale
    eye, tip = (np.array([[627, 315], [724, 311]]) - [x, y]) * scale
    ref = Image.fromarray(cv2.cvtColor(frame[y:y+140, x:x+208], cv2.COLOR_BGR2RGB))
    shot = head_view(posed, w, h, eye, tip, camera=(-1., .075, .69))
    board = Image.new('RGB', (w*2+12, h+174), '#132829')
    text(board, 29, 46, '普通夜鹰   /   鸣叫实拍', 36, bold=True)
    text(board, w+41, 46, '模型   /   张口峰值', 36, '#A9DEC7', True)
    board.paste(ref.resize((w, h), Image.Resampling.LANCZOS), (0, 92))
    board.paste(shot, (w+12, 92))
    text(board, 29, h+132, 'bl伯劳   ·   yeying.mp4   /   3.93 秒   ·   原帧局部放大', 27)
    text(board, w+41, h+132, f'XC815589   /   {peak/60:.2f} 秒   ·   按眼心和上喙尖对齐', 27)
    board.save(out/'nightjar-call-compare.jpg', quality=97, subsampling=0)


def review(source, out, previous=None, reference=None):
    bird = SPECIES['nightjar']
    m = Model(source / (bird.stem+'.glb'))
    q = clip(m, 'perch', np.zeros(1), [89, 176])
    frames = 307
    call = nightjar.calling(m, np.repeat(q, frames, 0), np.linspace(0., 1., frames))
    joints = {node['name']: i for i, node in enumerate(m.g['nodes'])}
    jaw = joints['FACIAL_C_Jaw']
    gape = (Rotation.from_quat(call[:, jaw])*Rotation.from_quat(q[:, jaw]).inv()).magnitude()
    peak = int(np.argmax(gape))
    active = np.flatnonzero(gape > 1.e-5)
    head = global_pose(m, call)[active[0]:active[-1]+1, joints['SKEL_Head']]
    if not np.allclose(head, head[0], atol=1.e-7, rtol=0.):
        raise ValueError('Skull moved during the sequence of calls')
    print(f'Peak frame {peak}/{frames-1} at {peak/60:.3f}s, jaw {np.degrees(gape[peak]):.2f} degrees')
    out.mkdir(exist_ok=True, parents=True)
    path = out/'nightjar-call.glb'
    freeze(m, bird, q=call[peak:peak+1]).save(path)
    posed = Model(path)
    p = points(posed)
    eye = p['teeth'][np.argsort(p['teeth'][:, 0])[:17]].mean(0)
    tip = p['body'][p['body'][:, 2].argmax()]
    pitch = np.arctan2(tip[1]-eye[1], tip[2]-eye[2])
    print(f'Calling profile: eye to tip {np.degrees(pitch):.2f} degrees')
    if abs(pitch - np.arctan2(4, 97)) > np.deg2rad(1.):
        raise ValueError('Calling posture differs from the reference frame')
    crop(posed, (-1., .09, .94), (0., .012, .050), .069).save(out/'nightjar-call.png')
    crop(posed, (-.39, .097, 1.), (0., .012, .050), .069).save(out/'nightjar-call-front.png')
    crop(posed, (0., .07, 1.), (.002, .012, .050), .068).save(out/'nightjar-call-face.png')
    crop(posed, (-1., 0., 0.), (0., .010, .049), .073).save(out/'nightjar-call-side.png')
    orthographic(posed, (-1., .072, .21), 1800, 1000).save(out/'nightjar-call-body.png')
    if reference:
        comparison(posed, reference, peak, out)
    if previous:
        # Do not normalize by bill length here. Lock the eye, scale, pitch,
        # lighting and camera to make a small tip extension inspectable.
        comp = Image.new('RGB', (2028, 810), '#132829')
        for i, (caption, sample) in enumerate([('调整前', Model(previous)), ('喙尖延长后', m)]):
            im = crop(freeze(sample, bird), (-1., 0., 0.), (0., .013, .065), .037, 1008, 624)
            comp.paste(im, (i*1020, 92))
            text(comp, 28+i*1020, 45, caption, 34, bold=True)
        text(comp, 28, 760, '普通夜鹰   /   同一机位和比例，喙尖前伸约 1.6 毫米，喙根与眼位保持不变。', 28)
        comp.save(out/'nightjar-tip.jpg', quality=98, subsampling=0)
    if (out/'index.html').is_file():
        write_page(out)


if __name__ == '__main__':
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--source', type=Path, default=REF/'refine/verified')
    ap.add_argument('--output', type=Path, default=OUT)
    ap.add_argument('--previous', type=Path)
    ap.add_argument('--reference', type=Path, help='Local 1280x720 yeying.mp4 for the comparison sheet')
    args = ap.parse_args()
    review(args.source, args.output, args.previous, args.reference)
